// worldgen-cli and P6-09e matter, sides and choice (docs/specs/p6-09e-matter-sides.md r2) 24
// `worldgen-cli-tests-matter-sides`: `report` v23 with the lines 18 appends to [great_matter], `report --matter` with
// the dossier's new blocks (`sides:`, `rumours:`, `endings:`, `crosses:`; a side of rule 11 ends its line with
// `; the dark party`), and the four new `hash --detail` lines of 15.4.
//
// Every case needs generator 0.63.0 and the switch UNMAPPED_P609E_API (the same switch as
// worldgen/tests/derive/p6_09e_api.hpp); before integration each returns with a MESSAGE.
//
// Written in part 1 with no build; compiled and run in part 2 (docs/reviews/p6-09e-tests-notes.md).

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "../../../worldgen/tests/derive/p6_09e_checks.hpp"
#include "cli_test_support.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P609E_API 1   // (the same switch as worldgen/tests/derive/p6_09e_api.hpp)

namespace {

using namespace clitest;
namespace ps = p609e_f;

bool integrated() {
#if defined(UNMAPPED_P609E_API)
    return worldgen::GENERATOR_VERSION == std::string_view(ps::VERSION);
#else
    return false;
#endif
}
#define P609E_CLI_REQUIRE_INTEGRATED()                                                               \
    do {                                                                                             \
        if (!integrated()) {                                                                         \
            MESSAGE("P6-09e not integrated (UNMAPPED_P609E_API, generator 0.63.0): case not run");   \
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
std::vector<std::string> lines_of(const std::string& text) {
    std::istringstream in(text);
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        if (!l.empty()) out.push_back(l);
    }
    return out;
}
// the lines of one block of a dossier: from the header `<name>:` of the matter at `rank` to the next unindented line
std::vector<std::string> block_of(const std::string& dossier, const std::string& name, std::size_t rank) {
    std::vector<std::string> out;
    std::size_t seen = 0;
    bool in = false;
    for (const std::string& l : ps::split(dossier, '\n')) {
        if (l == name + ":") {
            in = ++seen == rank;
            continue;
        }
        if (in && l.rfind("  ", 0) == 0) {
            out.push_back(l);
        } else {
            in = false;
        }
    }
    return out;
}

}  // namespace

TEST_SUITE("cli") {

TEST_CASE("cli P6-09e 18: report v23 appends its eighteen lines to [great_matter], from the stored rows") {
    P609E_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path full = make(sb, "full"), until = make(sb, "until", 0, 512, "hooks");
    const std::string rf = run_ok(sb, {"report", "--db", u8(full)}), ru = run_ok(sb, {"report", "--db", u8(until)});
    CHECK(rf.rfind(std::string(ps::REPORT_HEADER) + "\n", 0) == 0);
    CHECK(ru.rfind(std::string(ps::REPORT_HEADER) + "\n", 0) == 0);
    CHECK(rf.find('\r') == std::string::npos);
    const ps::World w = ps::read_world(u8(full));
    REQUIRE(w.ran);
    const auto block = ps::report_block(rf, "great_matter");
    const auto added = ps::block_lines_added(w);
    REQUIRE(added.size() == 18U);
    REQUIRE(block.size() >= added.size());
    CHECK(std::vector<std::string>(block.end() - static_cast<std::ptrdiff_t>(added.size()), block.end()) == added);
    CHECK(ps::report_block(ru, "great_matter").empty());   // only when the stage ran
    // `actors_by_role` has fourteen parts and `places_by_role` eight
    for (const std::string& l : block) {
        if (l.rfind("actors_by_role = ", 0) == 0) CHECK(ps::split(l.substr(17), '/').size() == 14U);
        if (l.rfind("places_by_role = ", 0) == 0) CHECK(ps::split(l.substr(17), '/').size() == 8U);
    }
    // the golden's block of this world (seed 0 at 512 of game/data), from the reference
    const auto g = ps::tokens(ps::world_value("shipped-0-512", "block"));
    REQUIRE(g.size() == 2U);
    CHECK(ps::lines_hash(block) == g[1]);
}

TEST_CASE("cli P6-09e 18: report --matter prints sides, rumours, endings and crosses, one line per stored row") {
    P609E_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{1}}) {
        CAPTURE(seed);
        const fs::path db = make(sb, "w" + std::to_string(seed), seed, 512);
        const std::string text = run_ok(sb, {"report", "--db", u8(db), "--matter"});
        CHECK(text.find('\r') == std::string::npos);
        const ps::World w = ps::read_world(u8(db));
        REQUIRE(w.rows("matter").size() >= 1U);
        CHECK(ps::headers_of_text(text) == ps::dossier_headers(w));
        // the order of the blocks of matter 1 (18): sides, rumours, actors, places, events, endings, keys, great
        // dungeons, hooks, crosses
        std::vector<std::string> order;
        for (const std::string& h : ps::headers_of_text(text)) {
            order.push_back(h.substr(0, h.find(':')));
            if (order.back() == "crosses") break;
        }
        CHECK(order == std::vector<std::string>{"sides", "rumours", "actors", "places", "events", "endings", "keys", "great dungeons", "hooks", "crosses"});
        for (std::size_t rank = 1; rank <= w.rows("matter").size(); ++rank) {
            const auto mid = static_cast<ps::I64>(rank);
            const auto sides = w.of("matter_side", mid);
            const auto lines = block_of(text, "sides", rank);
            REQUIRE(lines.size() == sides.size());
            for (std::size_t k = 0; k < sides.size(); ++k) {
                CAPTURE(lines[k]);
                CHECK(lines[k].rfind("  " + std::to_string(k + 1U) + ". ", 0) == 0);
                CHECK(lines[k].find(" wants to ") != std::string::npos);
                CHECK(lines[k].find("; voice: ") != std::string::npos);
                CHECK(lines[k].find("; court: ") != std::string::npos);
                // a side of rule 11, and only that side, ends with `; the dark party`
                const std::string tail = "; the dark party";
                const bool dark_tail = lines[k].size() >= tail.size() && lines[k].compare(lines[k].size() - tail.size(), tail.size(), tail) == 0;
                CHECK(dark_tail == (ps::num(sides[k], 2) == ps::RULE_DARK));
                // an opener: `opens by standing with` or `by winning over`; none: `cannot be joined`
                CHECK((lines[k].find("cannot be joined") != std::string::npos) == (ps::num(sides[k], 9) == 0));
                CHECK((lines[k].find("; voice: none") != std::string::npos) == (ps::num(sides[k], 8) == 0));
            }
            const auto endings = block_of(text, "endings", rank);
            const auto rows = w.of("matter_ending", mid);
            REQUIRE(endings.size() == rows.size());
            for (std::size_t k = 0; k < rows.size(); ++k) {
                CAPTURE(endings[k]);
                CHECK(endings[k].find("; favoured by ") != std::string::npos);
                // 18.1 W3 (L-E43, D-3): the tail is printed by `seal` (column 9) and the object's type (column 3): a
                // site, an artifact or a structure (8, 9, 10, 24) is sealed or loosed, a faction (7) hidden or exposed;
                // any other object (a realm, a settlement, a region, a race, an event) has no tail
                const ps::I64 seal = ps::num(rows[k], 9), type = ps::num(rows[k], 3);
                const bool thing = type == 8 || type == 9 || type == 10 || type == 24;
                CHECK((endings[k].find("; sealed") != std::string::npos) == (seal == 1 && thing));
                CHECK((endings[k].find("; hidden") != std::string::npos) == (seal == 1 && type == 7));
                CHECK((endings[k].find("; loosed") != std::string::npos) == (seal == 2 && thing));
                CHECK((endings[k].find("; exposed") != std::string::npos) == (seal == 2 && type == 7));
            }
            const auto rumours = block_of(text, "rumours", rank);
            const auto rr = w.of("matter_rumour", mid);
            REQUIRE(rumours.size() == rr.size());
            for (std::size_t k = 0; k < rr.size(); ++k) {
                CAPTURE(rumours[k]);
                CHECK((rumours[k].find(": of the matter, ") != std::string::npos) == (ps::num(rr[k], 2) == 0));
                if (ps::num(rr[k], 2) != 0) CHECK(rumours[k].find(": of side " + rr[k][2] + ", ") != std::string::npos);
                CHECK(rumours[k].find("; points at ") != std::string::npos);
            }
        }
        // every actor line names its side or says `uncommitted` when the actor is a realm or a faction of no side
        const auto actors = block_of(text, "actors", 1);
        const auto ar = w.of("matter_actor", 1);
        REQUIRE(actors.size() == ar.size());
        for (std::size_t k = 0; k < ar.size(); ++k) {
            CAPTURE(actors[k]);
            if (ps::num(ar[k], 6) != 0) CHECK(actors[k].find("; side " + ar[k][6]) != std::string::npos);
        }
        // --out writes the same text
        const fs::path out = sb.file("matter" + std::to_string(seed) + ".txt");
        run_ok(sb, {"report", "--db", u8(db), "--matter", "--out", u8(out)});
        const Bytes b = read_bytes(out);
        CHECK(std::string(b.begin(), b.end()) == text);
    }
}

TEST_CASE("cli P6-09e 15.4, 21: hash --detail gains the four table lines; nothing else moves against --until hooks") {
    P609E_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path full = make(sb, "full"), until = make(sb, "until", 0, 512, "hooks");
    const auto hf = lines_of(run_ok(sb, {"hash", "--db", u8(full), "--detail"})), hu = lines_of(run_ok(sb, {"hash", "--db", u8(until), "--detail"}));
    REQUIRE(hf.size() == hu.size());
    std::vector<std::string> have, want;
    for (const auto& [name, columns] : ps::tables()) want.push_back(name);
    for (std::size_t k = 0; k < hf.size(); ++k) {
        CAPTURE(hf[k]);
        if (hf[k].rfind("table matter", 0) == 0) {
            have.push_back(ps::tokens(hf[k]).at(1));
            CHECK(ps::tokens(hf[k]).at(1) == ps::tokens(hu[k]).at(1));
            continue;
        }
        if (hf[k].rfind("file ", 0) == 0 || hf[k].rfind("schema ", 0) == 0 || hf[k].rfind("table meta ", 0) == 0) continue;
        CHECK(hf[k] == hu[k]);   // 21: the stage changes no earlier table and no layer
    }
    std::sort(have.begin(), have.end());
    std::sort(want.begin(), want.end());
    CHECK(have == want);   // the twelve tables of 15.1, each once
    for (const char* t : {"matter_side", "matter_ending", "matter_rumour"}) {   // a world with realms has rows in them
        const std::string p = std::string("table ") + t + " ";
        const auto a = std::find_if(hf.begin(), hf.end(), [&](const std::string& l) { return l.rfind(p, 0) == 0; });
        const auto b = std::find_if(hu.begin(), hu.end(), [&](const std::string& l) { return l.rfind(p, 0) == 0; });
        REQUIRE(a != hf.end());
        REQUIRE(b != hu.end());
        CHECK(*a != *b);
    }
}

}  // TEST_SUITE
