// worldgen-cli and P6-09b the great matter (docs/specs/p6-09b-great-matter.md r2) 23 `worldgen-cli-tests-matter`:
// `report` v22 with the [great_matter] block (17) from the stored rows, `report --matter` (the dossier: every matter in
// rank order with its blocks, the same text with --out), its error on a world without the stage (exit 3, `the world has
// no great matter record`), `render --markers --matter` (off by default: the marker image moves only with the option),
// and the `hash --detail` lines of 14.4 (the eight new tables; nothing else moves between `--until hooks` and the full
// run but `file`, `schema` and `table meta`).
//
// Every case needs generator 0.62.0 and the switch UNMAPPED_P609B_API (the same switch as
// worldgen/tests/derive/p6_09b_api.hpp); before integration each returns with a MESSAGE. Written without a build.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "../../../worldgen/tests/derive/p6_09b_checks.hpp"
#include "cli_test_support.hpp"
#include "png_decode.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P609B_API 1   // (the same switch as worldgen/tests/derive/p6_09b_api.hpp)

namespace {

using namespace clitest;
namespace pm = p609b_f;

bool integrated() {
#if defined(UNMAPPED_P609B_API)
    return worldgen::GENERATOR_VERSION == std::string_view(pm::VERSION);
#else
    return false;
#endif
}
#define P609B_CLI_REQUIRE_INTEGRATED()                                                               \
    do {                                                                                             \
        if (!integrated()) {                                                                         \
            MESSAGE("P6-09b not integrated (UNMAPPED_P609B_API, generator 0.62.0): case not run");   \
            return;                                                                                  \
        }                                                                                            \
    } while (false)

fs::path game_data() { return fs::path(UNMAPPED_TEST_SOURCE_ROOT) / "game" / "data"; }
fs::path make(const Sandbox& sb, const std::string& name, std::uint64_t seed = 0, int size = 512, const std::string& until = "") {
    std::vector<std::string> args = {"--out", u8(sb.file(name + ".db")), "--data", u8(game_data()), "--seed", std::to_string(seed),
                                     "--map-size", std::to_string(size)};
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
std::string text_of(const fs::path& p) {
    const Bytes b = read_bytes(p);
    return std::string(b.begin(), b.end());
}
std::vector<std::string> detail_lines(const std::string& detail) {
    std::istringstream in(detail);
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        if (!l.empty()) out.push_back(l);
    }
    return out;
}

}  // namespace

TEST_SUITE("cli") {

TEST_CASE("cli P6-09b 17: report v22 holds [great_matter] after [quest_hooks], equal to the block of the stored rows") {
    P609B_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path full = make(sb, "full"), until = make(sb, "until", 0, 512, "hooks");
    const std::string rf = run_ok(sb, {"report", "--db", u8(full)}), ru = run_ok(sb, {"report", "--db", u8(until)});
    CHECK(rf.rfind(std::string(pm::REPORT_HEADER) + "\n", 0) == 0);
    CHECK(ru.rfind(std::string(pm::REPORT_HEADER) + "\n", 0) == 0);
    CHECK(rf.find('\r') == std::string::npos);
    const pm::World w = pm::read_world(u8(full));
    REQUIRE(w.ran);
    CHECK(pm::report_block(rf, "great_matter") == pm::block_lines(w));
    CHECK(pm::report_block(ru, "great_matter").empty());   // only when the stage ran
    const auto names = p607_f::block_names(rf);
    const auto at = std::find(names.begin(), names.end(), std::string("great_matter"));
    REQUIRE(at != names.end());
    REQUIRE(at != names.begin());
    CHECK(*(at - 1) == "quest_hooks");
    // the golden's block of this world (seed 0 at 512 of game/data), from the reference
    const auto g = pm::tokens(pm::world_value("shipped-0-512", "block"));
    REQUIRE(g.size() == 2U);
    CHECK(pm::lines_hash(pm::report_block(rf, "great_matter")) == g[1]);
}

TEST_CASE("cli P6-09b 17: report --matter prints the dossier; --out writes the same text; --force is needed to overwrite") {
    P609B_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "w", 1, 512);
    const std::string text = run_ok(sb, {"report", "--db", u8(db), "--matter"});
    const pm::World w = pm::read_world(u8(db));
    REQUIRE(w.rows("matter").size() >= 1U);
    CHECK(text.find('\r') == std::string::npos);
    CHECK(text.rfind("great matter: " + w.rows("matter")[0][7] + "\n", 0) == 0);
    CHECK(pm::skeleton_of_text(text) == pm::dossier_skeleton(w));
    const auto gs = pm::tokens(pm::world_value("shipped-1-512", "dossier_skeleton"));
    REQUIRE(gs.size() == 2U);
    CHECK(pm::lines_hash(pm::skeleton_of_text(text)) == gs[1]);
    // every lesser matter has its heading, in rank order
    std::size_t at = 0;
    for (std::size_t k = 1; k < w.rows("matter").size(); ++k) {
        const std::string head = "\nlesser matter " + w.rows("matter")[k][0] + ": " + w.rows("matter")[k][7] + "\n";
        const std::size_t next = text.find(head, at);
        CHECK_MESSAGE(next != std::string::npos, head);
        if (next != std::string::npos) at = next;
    }
    // the words of 16 name the rows: the state word of the great matter is on its second line
    const auto lines = pm::split(text, '\n');
    REQUIRE(lines.size() > 2U);
    CHECK(lines[1].find("; " + pm::state_words().at(static_cast<std::size_t>(pm::num(w.rows("matter")[0], 2))) + "; score " + w.rows("matter")[0][4]) !=
          std::string::npos);
    const fs::path out = sb.file("dossier.txt");
    run_ok(sb, {"report", "--db", u8(db), "--matter", "--out", u8(out)});
    REQUIRE(fs::exists(out));
    CHECK(text_of(out) == text);
    const ProcessResult again = sb.cli({"report", "--db", u8(db), "--matter", "--out", u8(out)});
    CHECK(again.exit_code != EXIT_OK);   // an existing file is not overwritten without --force
    run_ok(sb, {"report", "--db", u8(db), "--matter", "--out", u8(out), "--force"});
    CHECK(text_of(out) == text);
    CHECK(run_ok(sb, {"report", "--db", u8(db), "--matter"}) == text);   // the same text twice
}

TEST_CASE("cli P6-09b 17: report --matter on a world without the stage fails with exit 3 and its message") {
    P609B_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path until = make(sb, "until", 0, 512, "hooks");
    const ProcessResult r = sb.cli({"report", "--db", u8(until), "--matter"});
    CHECK(r.exit_code == EXIT_INPUT);
    CHECK_MESSAGE(r.err.find(pm::NO_STAGE_MESSAGE) != std::string::npos, r.err);
    CHECK(r.out.empty());
}

TEST_CASE("cli P6-09b 17: render --markers --matter rings the places of matter 1; without the option no marker pixel moves") {
    P609B_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "w", 0, 512);
    const pm::World w = pm::read_world(u8(db));
    const std::string year = w.meta.count("history_end_year") != 0U ? w.meta.at("history_end_year") : std::string("6000");
    const auto png = [&](const std::vector<std::string>& extra, const std::string& name) {
        std::vector<std::string> args = {"render", "--db", u8(db), "--composite", "map", "--out", u8(sb.file(name))};
        args.insert(args.end(), extra.begin(), extra.end());
        const ProcessResult r = sb.cli(args);
        INFO("stderr: ", r.err);
        REQUIRE(r.exit_code == EXIT_OK);
        // render writes a year-suffixed name with --year/--markers (P4-04): take the one file
        fs::path got;
        for (const auto& e : fs::directory_iterator(sb.file(""))) {
            const std::string f = e.path().filename().string();
            if (f.rfind(name.substr(0, name.size() - 4U), 0) == 0 && e.path().extension() == ".png") got = e.path();
        }
        REQUIRE_FALSE(got.empty());
        const pngtest::Image img = pngtest::decode(read_bytes(got));
        REQUIRE(img.ok);
        fs::remove(got);
        return img.rgb;
    };
    const auto off = png({"--year", year, "--markers"}, "off.png"), off2 = png({"--year", year, "--markers"}, "off2.png"),
               on = png({"--year", year, "--markers", "--matter"}, "on.png");
    REQUIRE(off.size() == on.size());
    CHECK(off == off2);
    CHECK(on != off);
    // the rings are small: a ring of two cells around the heart and of one cell around each other place
    std::size_t moved = 0;
    for (std::size_t i = 0; i + 2U < on.size(); i += 3U) moved += (on[i] != off[i] || on[i + 1U] != off[i + 1U] || on[i + 2U] != off[i + 2U]) ? 1U : 0U;
    const std::size_t places = w.of("matter_place", 1).size();
    CHECK(moved > 0U);
    CHECK(moved <= places * 81U);   // at most a 9 x 9 block of pixels per place at 512 (a generous bound on a two-cell ring)
    // --matter without --markers is refused or changes nothing but never crashes
    const ProcessResult r = sb.cli({"render", "--db", u8(db), "--composite", "map", "--matter", "--out", u8(sb.file("x.png"))});
    CHECK((r.exit_code == EXIT_OK || r.exit_code == EXIT_USAGE));
}

TEST_CASE("cli P6-09b 14.4, 3: hash --detail gains the eight table lines; --until hooks differs in them, file, schema and meta only") {
    P609B_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path full = make(sb, "full"), until = make(sb, "until", 0, 512, "hooks");
    const auto hf = detail_lines(run_ok(sb, {"hash", "--db", u8(full), "--detail"})), hu = detail_lines(run_ok(sb, {"hash", "--db", u8(until), "--detail"}));
    REQUIRE(hf.size() == hu.size());
    std::size_t new_lines = 0;
    for (std::size_t k = 0; k < hf.size(); ++k) {
        CAPTURE(hf[k]);
        if (pm::moved_line(hf[k])) {
            if (hf[k].rfind("table matter", 0) == 0) {
                ++new_lines;
                CHECK(pm::tokens(hf[k]).at(1) == pm::tokens(hu[k]).at(1));
                // enabled 1 on a world with realms: every table but possibly matter_key, matter_dungeon and matter_hook has rows
                if (hf[k].rfind("table matter_kind ", 0) == 0 || hf[k].rfind("table matter ", 0) == 0 || hf[k].rfind("table matter_place ", 0) == 0 ||
                    hf[k].rfind("table matter_actor ", 0) == 0 || hf[k].rfind("table matter_event ", 0) == 0) {
                    CHECK(hf[k] != hu[k]);
                }
            }
            continue;
        }
        CHECK(hf[k] == hu[k]);   // 20: the stage changes no earlier table and no layer
    }
    CHECK(new_lines == 12U);   // P6-09e 15.1: twelve tables
    // the eight lines are the eight tables of 14.1, each once (hash --detail lists tables by name)
    std::vector<std::string> have, want = pm::tables();
    for (const std::string& l : hf) {
        if (l.rfind("table matter", 0) == 0) have.push_back(pm::tokens(l).at(1));
    }
    std::sort(have.begin(), have.end());
    std::sort(want.begin(), want.end());
    CHECK(have == want);
    CHECK(run_ok(sb, {"hash", "--db", u8(full), "--detail"}) == run_ok(sb, {"hash", "--db", u8(full), "--detail"}));
}

}  // TEST_SUITE
