// worldgen-cli and P6-08a creatures of place and land moods (docs/specs/p6-08a-creatures-of-place.md r2) 23.1
// `worldgen-cli-tests-creatures`: `generate --until plans|moods|creatures|hooks` (3 [r2]: hooks runs last), report v16's
// [moods] and [creatures] blocks only when their stage ran (17), [r2] `report --creatures` (17.1), `render --markers`
// with `--no-moods` and `--no-creatures` (18), and in the slow suite the identity of every table, layer and history
// report but meta, the four new tables and [r2] the four hooks tables (whose rows of templates 1 to 25 are compared) on
// shipped seeds 0 and 1 at 1024 against 0.56.0 (worldgen/tests/golden/p6-08a-identity.txt, 13.4).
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
#include "../../../worldgen/tests/p6_09a_identity.hpp"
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
    return (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0")))))));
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

// `control`: the control root of P6-09a (L-A42 (a)), on which the engine writes the 0.60.0 world; the identity case uses it.
fs::path make(const Sandbox& sb, const std::string& name, std::uint64_t seed = 0, int size = 512, const std::string& until = "", bool control = false) {
    std::vector<std::string> args = {"--out", u8(sb.file(name + ".db")), "--data", u8(control ? clitest::control_data() : fs::path(UNMAPPED_TEST_SOURCE_ROOT) / "game" / "data"),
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

TEST_CASE("cli P6-08a 3 [r2], 13.4, 17: --until plans, moods, creatures and hooks write the stages' tables, keys and report blocks only") {
    P608A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path plans = make(sb, "plans", 0, 512, "plans"), moods = make(sb, "moods", 0, 512, "moods"),
                   creatures = make(sb, "creatures", 0, 512, "creatures"), full = make(sb, "full", 0, 512, "hooks");
    const std::string hp = run_ok(sb, {"hash", "--db", u8(plans), "--detail"}), hm = run_ok(sb, {"hash", "--db", u8(moods), "--detail"}),
                      hc = run_ok(sb, {"hash", "--db", u8(creatures), "--detail"}), hf = run_ok(sb, {"hash", "--db", u8(full), "--detail"});
    const auto line_of = [](const std::string& text, const char* t) {
        const std::size_t at = text.find(t);
        return at == std::string::npos ? std::string() : text.substr(at, text.find('\n', at) - at);
    };
    for (const char* t : {"table land_mood ", "table creature_kind ", "table creature_rule ", "table creature_place "}) {
        CAPTURE(t);
        const bool is_mood = std::string_view(t) == "table land_mood ";
        // Every world holds every table (the schema is fixed): a stage that has not run leaves its tables empty, so
        // their hash lines equal those of the world before it (integration reading I-2).
        REQUIRE_FALSE(line_of(hp, t).empty());
        CHECK((line_of(hm, t) != line_of(hp, t)) == is_mood);
        CHECK(line_of(hc, t) != line_of(hp, t));
        CHECK(line_of(hf, t) == line_of(hc, t));
    }
    // [r2] 3: hooks runs after creatures: --until creatures writes no hook, --until hooks writes them
    for (const char* t : {"table quest_template ", "table quest_hook "}) {
        CAPTURE(t);
        CHECK(line_of(hc, t) == line_of(hp, t));
        CHECK(line_of(hf, t) != line_of(hc, t));
    }
    // --until hooks is the full run but for the stage matter (P6-09b, 0.62.0), which follows it: every line of
    // hash --detail but `file`, `schema`, `table meta` and the eight matter tables
    const fs::path deflt = make(sb, "default", 0, 512);
    const auto before_matter = [](const std::string& text) {
        std::vector<std::string> out;
        for (const std::string& l : lines_of(text)) {
            if (!starts_with(l, "file ") && !starts_with(l, "schema ") && !starts_with(l, "table meta ") && !starts_with(l, "table matter")) out.push_back(l);
        }
        return out;
    };
    const std::string hd = run_ok(sb, {"hash", "--db", u8(deflt), "--detail"});
    CHECK(before_matter(hd) == before_matter(hf));
    CHECK(before_matter(hf).size() > 20U);
    CHECK(run_ok(sb, {"hash", "--db", u8(deflt)}) == run_ok(sb, {"hash", "--db", u8(make(sb, "matter", 0, 512, "matter"))}));   // the last stage's --until is the full run
    const pa::World wc = pa::load_world(u8(creatures)), wf = pa::load_world(u8(full));
    CHECK(wc.stages.back() == "creatures");
    CHECK(wf.stages.back() == "hooks");   // `full` is the --until hooks world
    const std::string rp = run_ok(sb, {"report", "--db", u8(plans)}), rm = run_ok(sb, {"report", "--db", u8(moods)}),
                      rf = run_ok(sb, {"report", "--db", u8(full)});
    for (const std::string* r : {&rp, &rm, &rf}) CHECK(starts_with(*r, "# worldgen report v23"));
    CHECK_FALSE(contains(rp, "\n[moods]\n"));
    CHECK(contains(rm, "\n[moods]\n"));
    CHECK_FALSE(contains(rm, "\n[creatures]\n"));
    CHECK(contains(rf, "\n[moods]\n"));
    CHECK(contains(rf, "\n[creatures]\n"));
    // 17: the blocks come after every v15 section, [moods] before [creatures], and say what the tables hold
    CHECK(rf.find("\n[moods]\n") < rf.find("\n[creatures]\n"));
    const pa::World& w = wf;
    CHECK(contains(rf, "\nmoods = " + pa::d(static_cast<pa::I64>(w.moods.size())) + "\n"));
    CHECK(contains(rf, "\nplaces = " + pa::d(static_cast<pa::I64>(w.places.size())) + "\n"));
    CHECK(contains(rf, "\nkinds = " + pa::d(static_cast<pa::I64>(w.kinds.size())) + "/" + pa::d(static_cast<pa::I64>(w.rules.size())) + "\n"));
    // [r2] 17: the new lines
    for (const char* l : {"\ncurse_unplaced = ", "\ncourt_unplaced = ", "\ncorrupt_floor = ", "\nhearts = ", "\ndwellers = ", "\nfriendly = "}) {
        CAPTURE(l);
        CHECK(contains(rf, l));
    }
}

TEST_CASE("cli P6-08a 17.1 [r2]: report --creatures prints the header and one `p<id> <x>,<y> <why>` line per place; the header only without creatures") {
    P608A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "world"), moods = make(sb, "moods", 0, 512, "moods");
    const pa::World w = pa::load_world(u8(db));
    const std::vector<std::string> lines = lines_of(run_ok(sb, {"report", "--db", u8(db), "--creatures"}));
    REQUIRE(lines.size() == w.places.size() + 1U);
    CHECK(lines[0] == "# worldgen creatures v1");
    for (std::size_t i = 0; i < w.places.size(); ++i) {
        const auto& p = w.places[i];
        CAPTURE(lines[i + 1]);
        CHECK(starts_with(lines[i + 1], "p" + pa::d(p[0].integer) + " " + pa::d(p[8].integer) + "," + pa::d(p[9].integer) + " "));
    }
    CHECK(lines_of(run_ok(sb, {"report", "--db", u8(moods), "--creatures"})) == std::vector<std::string>{"# worldgen creatures v1"});
    // --out writes the same text; a second write needs --force
    const fs::path out = sb.file("why.txt");
    run_ok(sb, {"report", "--db", u8(db), "--creatures", "--out", u8(out)});
    CHECK(lines_of(read_text(out)) == lines);
    CHECK(sb.cli({"report", "--db", u8(db), "--creatures", "--out", u8(out)}).exit_code != EXIT_OK);
    run_ok(sb, {"report", "--db", u8(db), "--creatures", "--out", u8(out), "--force"});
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

TEST_CASE("cli P6-08a 13.4 (slow) [r2]: shipped seeds 0 and 1 at 1024 keep every 0.56.0 table but the new and hooks ones, every layer, both history reports and hooks 1 to 25") {
    P608A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    std::vector<std::string> want, got;
    for (const std::string& l : pa::identity_golden_lines()) {
        if (starts_with(l, "shipped-0-1024 ") || starts_with(l, "shipped-1-1024 ")) want.push_back(l);
    }
    REQUIRE(want.size() > 100U);
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{1}}) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        const fs::path db = make(sb, name, seed, 1024, "", true);   // P6-09a L-A42: the control root
        for (const std::string& line : lines_of(run_ok(sb, {"hash", "--db", u8(db), "--detail"}))) {
            if (starts_with(line, "file ") || starts_with(line, "schema ") || starts_with(line, "table meta ") || starts_with(line, "table land_mood ") ||
                starts_with(line, "table creature_kind ") || starts_with(line, "table creature_rule ") || starts_with(line, "table creature_place ") ||
                starts_with(line, "table quest_template ") || starts_with(line, "table quest_template_param ") || starts_with(line, "table quest_hook ") ||
                starts_with(line, "table quest_hook_param ") ||
                // P6-09a 20.2 step 9: the tables of later stages (P6-08d sky, P6-09 structures) are not in the 0.56.0 record
                starts_with(line, "table sky_") || starts_with(line, "table structure"))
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
        for (const std::string& l : pa::hook_row_lines(pa::load_world(u8(db)))) got.push_back(name + " " + l);   // [r2]
    }
    CHECK(p609a_identity::narrowed(got) == p609a_identity::narrowed(want));   // P6-09a 20.2 step 9: without the catalogue lines and the report hashes
}

}  // TEST_SUITE
