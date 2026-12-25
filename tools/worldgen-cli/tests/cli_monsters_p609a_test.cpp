// worldgen-cli and P6-09a named monsters (docs/specs/p6-09a-named-monsters.md r1) 20.3
// `worldgen-cli-tests-named-monsters`: `report --history` v24 at both levels (12), `report` v21 with the
// `kin_removed` line (12, 14), and the `hash --detail` lines of the control (16 I-2) against the identity golden
// worldgen/tests/golden/p6-09a-identity.txt (recorded from 0.60.0).
//
// Every case needs generator 0.61.0 and the switch UNMAPPED_P609A_API below (the same name as in
// worldgen/tests/history/p6_09a_api.hpp); before integration each returns with a MESSAGE. Written from the spec and
// not compiled by the test writer.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "cli_test_support.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P609A_API 1

namespace {

using namespace clitest;

bool integrated() {
#if defined(UNMAPPED_P609A_API)
    return worldgen::GENERATOR_VERSION == std::string_view("0.61.0");
#else
    return false;
#endif
}
#define P609A_CLI_REQUIRE_INTEGRATED()                                                             \
    do {                                                                                           \
        if (!integrated()) {                                                                       \
            MESSAGE("P6-09a not integrated (UNMAPPED_P609A_API, generator 0.61.0): case not run"); \
            return;                                                                                \
        }                                                                                          \
    } while (false)

const std::vector<std::string>& new_kinds() {
    static const std::vector<std::string> v = {"griffin", "hag", "hydra", "lake_serpent"};
    return v;
}
const std::vector<std::string>& stats_keys() {
    static const std::vector<std::string> v = {"monsters_moved", "monsters_maimed", "wastings_laid", "monster_floor", "monsters_new_kinds"};
    return v;
}
fs::path game_data() { return fs::path(UNMAPPED_TEST_SOURCE_ROOT) / "game" / "data"; }
fs::path make(const Sandbox& sb, const std::string& name, const fs::path& data, std::uint64_t seed, int size = 512) {
    return sb.generate({"--out", u8(sb.file(name + ".db")), "--data", u8(data), "--seed", std::to_string(seed), "--map-size",
                        std::to_string(size)});
}
std::string run_ok(const Sandbox& sb, const std::vector<std::string>& args) {
    const ProcessResult r = sb.cli(args);
    INFO("stderr: ", r.err);
    REQUIRE(r.exit_code == EXIT_OK);
    return r.out;
}
[[maybe_unused]] bool has_line(const std::string& text, const std::string& line) { return ("\n" + text).find("\n" + line + "\n") != std::string::npos; }
std::string value_of(const std::string& text, const std::string& key) {
    const std::string t = "\n" + text;
    const std::size_t at = t.find("\n" + key + " = ");
    if (at == std::string::npos) return "<none>";
    const std::size_t from = at + key.size() + 4U;
    return t.substr(from, t.find('\n', from) - from);
}
// 16 I-2, 20.5: the shipped data without the four monster files and with floor_after_permille 0, in the sandbox.
fs::path kinds_off_root(const Sandbox& sb) {
    const fs::path dst = sb.file("kinds-off");
    fs::copy(game_data(), dst, fs::copy_options::recursive);
    for (const std::string& k : new_kinds()) REQUIRE(fs::remove(dst / "monsters" / (k + ".toml")));
    const fs::path tuning = dst / "history" / "monsters.toml";
    std::istringstream in(read_text(tuning));
    std::string out;
    bool done = false;
    for (std::string l; std::getline(in, l);) {
        if (l.rfind("floor_after_permille", 0) == 0) {
            l = "floor_after_permille = 0";
            done = true;
        }
        out += l + "\n";
    }
    REQUIRE(done);
    write_text(tuning, out);
    // the engine's reading E-4 (lead ruling L-A20): `creatures_kin` refuses a pair whose monster kind is gone, so
    // the kinds-off root also drops `kin` (the lines from `kin = [` to the closing `]`)
    const fs::path creatures = dst / "derive" / "creatures.toml";
    std::istringstream cin_(read_text(creatures));
    std::string kept;
    bool in_kin = false, dropped = false;
    for (std::string l; std::getline(cin_, l);) {
        if (!in_kin && l.rfind("kin =", 0) == 0) {
            in_kin = l.find(']') == std::string::npos;
            dropped = true;
            continue;
        }
        if (in_kin) {
            in_kin = l.rfind("]", 0) != 0;
            continue;
        }
        kept += l + "\n";
    }
    REQUIRE(dropped);
    write_text(creatures, kept);
    return dst;
}
// case -> line key (`table x`, `layer x`, `schema`, `file`) -> the detail line
std::map<std::string, std::map<std::string, std::string>> identity() {
    std::map<std::string, std::map<std::string, std::string>> out;
    std::istringstream in(read_text(fs::path(UNMAPPED_TEST_SOURCE_ROOT) / "worldgen" / "tests" / "golden" / "p6-09a-identity.txt"));
    for (std::string l; std::getline(in, l);) {
        if (l.empty() || l[0] == '#') continue;
        const std::size_t sp = l.find(' ');
        const std::string line = l.substr(sp + 1);
        out[l.substr(0, sp)][line.substr(0, line.rfind(' '))] = line;
    }
    return out;
}

}  // namespace

TEST_SUITE("cli") {

TEST_CASE("cli P6-09a 12: report --history is format v24 at both levels and ends [stats] with the five new lines") {
    P609A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path w = make(sb, "shipped", game_data(), 0);
    for (const char* level : {"summary", "full"}) {
        CAPTURE(level);
        const std::string text = run_ok(sb, {"report", "--db", u8(w), "--history", "--level", level});
        CHECK(text.rfind("# worldgen history v24\n", 0) == 0);
        if (std::string(level) == "summary") {   // spec 12: the [stats] lines are "full only"
            CHECK(("\n" + text).find("\nmonsters_moved = ") == std::string::npos);
            continue;
        }
        std::size_t at = 0;
        for (const std::string& key : stats_keys()) {
            const std::size_t next = ("\n" + text).find("\n" + key + " = ", at);
            REQUIRE_MESSAGE(next != std::string::npos, key);
            CHECK(next >= at);
            at = next;
        }
        // the five lines close the block: nothing but them follows monsters_moved
        const std::string tail = ("\n" + text).substr(("\n" + text).find("\nmonsters_moved = ") + 1U);
        std::istringstream in(tail);
        std::vector<std::string> keys;
        for (std::string l; std::getline(in, l);) {
            if (l.empty() || l[0] == '[') break;
            keys.push_back(l.substr(0, l.find(" = ")));
        }
        CHECK(keys == stats_keys());
        const std::string nk = value_of(text, "monsters_new_kinds");
        CHECK(std::count(nk.begin(), nk.end(), '/') == 3);
        const std::string floor = value_of(text, "monster_floor");
        CHECK((floor == "0" || floor == "1"));
    }
}

TEST_CASE("cli P6-09a 12, 14: report is format v21, counts 13 monster kinds and prints kin_removed in [creatures]") {
    P609A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path w = make(sb, "shipped", game_data(), 0);
    const std::string text = run_ok(sb, {"report", "--db", u8(w)});
    CHECK(text.rfind("# worldgen report v21\n", 0) == 0);
    CHECK(value_of(text, "monster_kinds") == "13");
    const std::string removed = value_of(text, "kin_removed");
    REQUIRE(removed != "<none>");
    CHECK(removed.find_first_not_of("0123456789") == std::string::npos);
    const std::size_t block = text.find("[creatures]"), line = text.find("\nkin_removed = ");
    REQUIRE(block != std::string::npos);
    CHECK(line > block);
    CHECK(text.find("\n[", block + 1U) > line);   // inside the block
    const std::string detail = run_ok(sb, {"hash", "--db", u8(w), "--detail"});
    CHECK(detail.find("\nschema ") != std::string::npos);
    const std::string twice = run_ok(sb, {"report", "--db", u8(w)});
    CHECK(twice == text);
}

TEST_CASE("cli P6-09a 16 I-2: hash --detail of the kinds-off world equals 0.60.0's in every line but six") {
    P609A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path root = kinds_off_root(sb);
    const std::set<std::string> free = {"file", "schema", "table meta", "table event_kind", "table event_kind_role",
                                        "table event_kind_value"};
    const auto golden = identity();
    for (const std::uint64_t seed : {0U, 42U}) {
        CAPTURE(seed);
        const auto& old = golden.at("shipped-" + std::to_string(seed) + "-512");
        const fs::path w = make(sb, "off-" + std::to_string(seed), root, seed);
        std::istringstream in(run_ok(sb, {"hash", "--db", u8(w), "--detail"}));
        std::map<std::string, std::string> now;
        for (std::string l; std::getline(in, l);) now[l.substr(0, l.rfind(' '))] = l;
        CHECK(now.size() == old.size());
        for (const auto& [key, line] : old) {
            if (free.count(key) != 0U) continue;
            CAPTURE(key);
            REQUIRE(now.count(key) == 1U);
            CHECK(now.at(key) == line);
        }
        const std::string h = run_ok(sb, {"report", "--db", u8(w), "--history", "--level", "full"});
        CHECK(h.rfind("# worldgen history v24\n", 0) == 0);
        for (const char* key : {"monsters_moved", "monsters_maimed", "wastings_laid", "monster_floor"}) CHECK(value_of(h, key) == "0");
        const std::string nk = value_of(h, "monsters_new_kinds");
        CHECK_MESSAGE(nk == "0", nk);   // lead ruling L-A13: `0` when the data has no new kind
        CHECK(value_of(run_ok(sb, {"report", "--db", u8(w)}), "monster_kinds") == "9");
    }
}

TEST_CASE("cli P6-09a 4.1: generate refuses a monster kind that fails a data check, with exit 3 and the field named") {
    P609A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path dst = sb.file("bad-data");
    fs::copy(game_data(), dst, fs::copy_options::recursive);
    const fs::path griffin = dst / "monsters" / "griffin.toml";
    std::istringstream in(read_text(griffin));
    std::string out;
    for (std::string l; std::getline(in, l);) out += (l.rfind("roams", 0) == 0 ? std::string("roams = 5") : l) + "\n";
    write_text(griffin, out);
    const ProcessResult r = sb.cli({"generate", "--out", u8(sb.file("bad.db")), "--data", u8(dst), "--seed", "0", "--map-size", "512"});
    CHECK(r.exit_code == EXIT_INPUT);
    CHECK_MESSAGE(r.err.find("roams") != std::string::npos, r.err);
    CHECK_FALSE(fs::exists(sb.file("bad.db")));
}

}  // TEST_SUITE
