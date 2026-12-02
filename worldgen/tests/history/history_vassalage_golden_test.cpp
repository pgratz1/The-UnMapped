// Spec FA-01 (docs/specs/fa-01-vassalage.md r2) 20.3: the golden file worldgen/tests/golden/fa-01-vassalage.txt,
// written by the independent reference (worldgen/tests/reference/fa_01_vassalage_reference.py golden):
//   - `vector <name> <count> <sha256>`: the formula vectors recomputed by fa_01_checks.hpp's port (runs before
//     integration: it checks the port against the reference);
//   - `streams ...`: the seven stream names of 13.1;
//   - per world case (recorded at integration with --inputs; PENDING until then): the hashes of the vassal rows, the
//     events 121 to 128 with their values and causes, the kind 40 events, and the stats of 16.1, compared with the
//     C++ world's rows by the same rules (fa_01_checks.hpp's stats; the hashes by the reference's repr encoding are
//     the validation specialist's to compare, so the C++ side checks the stats lines).

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "fa_01_checks.hpp"
#include "worldgen/core/sha256.hpp"

namespace {

namespace fs = std::filesystem;

std::vector<std::string> golden_lines() {
    std::ifstream in(history_test::source_root() / "worldgen" / "tests" / "golden" / "fa-01-vassalage.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing golden/fa-01-vassalage.txt");
    std::vector<std::string> out;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line[0] != '#') out.push_back(line);
    }
    return out;
}
std::vector<std::string> words(const std::string& s) {
    std::istringstream in(s);
    std::vector<std::string> out;
    std::string w;
    while (in >> w) out.push_back(w);
    return out;
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-01 20.3: the reference's formula vectors equal the C++ port's") {
    const auto v = fa01_f::vectors();
    std::int64_t seen = 0;
    for (const std::string& line : golden_lines()) {
        const auto w = words(line);
        if (w.empty() || w[0] != "vector") continue;
        REQUIRE(w.size() == 4U);
        CAPTURE(w[1]);
        const auto it = v.find(w[1]);
        REQUIRE(it != v.end());
        std::string text;
        for (const std::string& x : it->second) text += x + "\n";
        CHECK(std::to_string(it->second.size()) == w[2]);
        CHECK(worldgen::sha256_hex(text) == w[3]);
        ++seen;
    }
    CHECK(seen == static_cast<std::int64_t>(v.size()));
}

TEST_CASE("FA-01 13.1: the golden file's streams are the adapter's") {
    bool found = false;
    for (const std::string& line : golden_lines()) {
        const auto w = words(line);
        if (w.empty() || w[0] != "streams") continue;
        found = true;
        CHECK(std::vector<std::string>(w.begin() + 1, w.end()) == fa01api::streams());
    }
    CHECK(found);
}

TEST_CASE("FA-01 20.3: the world cases' stats equal the reference's") {
    FA01_REQUIRE_INTEGRATED();
    std::string name;
    std::map<std::string, std::map<std::string, std::string>> want;
    for (const std::string& line : golden_lines()) {
        const auto w = words(line);
        if (w.size() >= 2U && w[0] == "case") {
            name = w.size() == 3U && w[2] == "PENDING" ? "" : w[1];
            if (name.empty()) MESSAGE("golden case " << w[1] << " is PENDING (recorded by validation)");
        } else if (w.size() == 3U && w[0] == "stat" && !name.empty()) {
            want[name][w[1]] = w[2];
        }
    }
    for (const auto& [case_name, stats] : want) {
        CAPTURE(case_name);
        // case names: vassalage-small-<seed>-512, vassalage-forced-0-512, zero-0-512, shipped-42-1024
        const std::size_t a = case_name.rfind('-');
        const std::size_t b = case_name.rfind('-', a - 1);
        const std::uint64_t seed = std::stoull(case_name.substr(b + 1, a - b - 1));
        const std::int64_t size = std::stoll(case_name.substr(a + 1));
        const std::string kind = case_name.substr(0, b);
        const worldgen::data::ContentSet& c = kind == "vassalage-small"    ? fa01api::small_content()
                                              : kind == "vassalage-forced" ? fa01api::forced_content()
                                              : kind == "zero"             ? fa01api::zero_content()
                                                                           : fa01api::shipped();
        const fa01_check::World w = fa01_check::rows_of(fa01api::generated(seed, size, c, kind));
        for (const auto& [k, v] : fa01_check::stats(w)) {
            CAPTURE(k);
            CHECK(stats.at(k) == v);
        }
    }
}

}  // TEST_SUITE
