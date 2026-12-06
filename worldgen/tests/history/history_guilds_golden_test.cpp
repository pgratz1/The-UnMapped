// Spec FA-03 (docs/specs/fa-03-guilds.md r1) 18.3: worldgen/tests/golden/fa-03-guilds.txt, written by
// worldgen/tests/reference/fa_03_guilds_reference.py (never from C++ output):
//   - the formula vectors recomputed by fa_03_checks.hpp's port (runs before integration);
//   - the streams and kinds lines against the spec's names, the fixture files' hashes and the six definitions of
//     10.2 (run before integration);
//   - the shipped data's definitions against 10.2 (after integration; a calibrated window is reported, not failed).
// The world cases of the golden file are recorded by the reference's whole-world replay (integration part 3); their
// stat lines are compared with the C++ worlds by fa_03_property_common.hpp's golden_case (property parts a, b, d and
// the slow suite), their table hashes by the reference itself (`check-world --replay`, `golden - --inputs DIR`).

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "fa_03_checks.hpp"
#include "fa_03a_api.hpp"
#include "worldgen/core/sha256.hpp"

namespace {

std::vector<std::string> golden_lines() {
    std::ifstream in(history_test::source_root() / "worldgen" / "tests" / "golden" / "fa-03-guilds.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing golden/fa-03-guilds.txt");
    std::vector<std::string> out;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line[0] != '#') out.push_back(line);
    }
    return out;
}
std::string file_text(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-03 18.3: the reference's formula vectors equal the C++ port's") {
    const auto v = fa03_f::vectors();
    std::int64_t seen = 0;
    for (const std::string& line : golden_lines()) {
        std::istringstream in(line);
        std::string tag, name, count, sha;
        in >> tag >> name >> count >> sha;
        if (tag != "vector") continue;
        CAPTURE(name);
        const auto it = v.find(name);
        REQUIRE(it != v.end());
        std::string text;
        for (const std::string& x : it->second) text += x + "\n";
        CHECK(std::to_string(it->second.size()) == count);
        CHECK(worldgen::sha256_hex(text) == sha);
        if (worldgen::sha256_hex(text) != sha) {
            MESSAGE("first lines of the port's " << name << ":\n" << text.substr(0, 600));
        }
        ++seen;
    }
    CHECK(seen == static_cast<std::int64_t>(v.size()));
}

TEST_CASE("FA-03 10.1, 11.1: the golden file's streams and kinds are the spec's") {
    std::string streams = "streams", kinds = "kinds";
    for (const std::string& s : fa03api::streams()) streams += " " + s;
    for (const auto& [id, key] : fa03api::new_kinds()) kinds += " " + std::to_string(id) + "=" + key;
    const auto ls = golden_lines();
    CHECK(std::find(ls.begin(), ls.end(), streams) != ls.end());
    CHECK(std::find(ls.begin(), ls.end(), kinds) != ls.end());
}

TEST_CASE("FA-03 10.4: the fixture files are the reference's and read back") {
    std::int64_t n = 0;
    for (const std::string& line : golden_lines()) {
        std::istringstream in(line);
        std::string tag, name, sha;
        in >> tag >> name >> sha;
        if (tag != "fixture") continue;
        CAPTURE(name);
        CHECK(worldgen::sha256_hex(file_text(fa03api::guilds_dir() / (name + ".toml"))) == sha);
        const fa03api::Tuning t = fa03api::fixture(name);
        for (const fa03api::Field& f : fa03api::fields()) {
            if (f.name == "drive_permille" && fa03aapi::engine_is_038()) continue;   // FA-03a 3.1: replaced by drive_ppm
            CAPTURE(f.name);
            if (f.record) {
                CHECK(t.r.count(f.name) == 1U);
            } else {
                CHECK(t.at(f.name) >= f.lo);
                CHECK(t.at(f.name) <= f.hi);
            }
        }
        ++n;
    }
    CHECK(n == 3);
    // 10.4's fixture tunings
    const fa03api::Tuning small = fa03api::fixture("guilds-small");
    for (const auto& [k, v] : std::map<std::string, std::int64_t>{{"found_permille", 200}, {"grow_permille", 200},
                                                                  {"spread_permille", 300}, {"word_permille", 100},
                                                                  {"word_years", 20},      {"drive_ppm", 300000},
                                                                  {"return_years", 50},    {"reopen_years", 10},
                                                                  {"guild_open_permille", 50},
                                                                  {"guild_late_permille", 300}}) {
        CAPTURE(k);
        CHECK(small.at(k) == v);
    }
    const fa03api::Tuning forced = fa03api::fixture("guilds-forced");
    CHECK(forced.at("found_permille") == 1000);
    CHECK(forced.at("drive_ppm") == 1000000);
    CHECK(forced.at("founder_skill_min") == 0);
    CHECK(fa03api::fixture("zero").at("enabled") == 0);
}

TEST_CASE("FA-03 10.2: the golden file's definitions are the spec's six") {
    std::vector<std::string> want;
    for (const auto& g : fa03api::guild_defs()) {
        want.push_back("guilds " + std::to_string(g.order) + " " + g.key + " " + g.side + " " + std::to_string(g.hidden) +
                       " " + std::to_string(g.min_kind) + " " + std::to_string(g.open_permille) + " " +
                       std::to_string(g.late_permille));
    }
    std::vector<std::string> got;
    for (const std::string& line : golden_lines()) {
        if (line.rfind("guilds ", 0) == 0) got.push_back(line);
    }
    CHECK(got == want);
    CHECK(fa03_f::data_messages(fa03api::guild_defs()).empty());
}

TEST_CASE("FA-03 10.2: the shipped guild definitions are 10.2's (windows may be calibrated)") {
    FA03_REQUIRE_INTEGRATED();
    const auto win = fa03api::windows_of(fa03api::shipped());
    REQUIRE(win.size() == 6U);
    for (const auto& g : fa03api::guild_defs()) {
        CAPTURE(g.key);
        const auto it = win.find(g.order);
        REQUIRE(it != win.end());
        CHECK(it->second.first >= 150);   // 16.3: open_permille no earlier than 150
        CHECK(it->second.first < it->second.second);
        if (it->second != std::make_pair(g.open_permille, g.late_permille)) {
            MESSAGE("calibrated: " << g.key << " windows " << it->second.first << ", " << it->second.second);
        }
    }
}

}  // TEST_SUITE
