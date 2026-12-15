// Spec FA-04 (docs/specs/fa-04-knightly-orders.md r1) 20: the golden file worldgen/tests/golden/fa-04-orders.txt
// (written by worldgen/tests/reference/fa_04_orders_reference.py golden, never from C++ output). Run now: the formula
// vectors recomputed by fa_04_checks.hpp's port (count and SHA-256 of each vector's lines), the streams, kinds,
// salience and templates lines against fa_04_api.hpp, and the fixture files' hashes. The world cases' stats are
// compared with the C++ worlds by the property files (fa_04_property_common.hpp's golden_case).

#include <doctest/doctest.h>

#include <cstdint>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "../p3_01_history_support.hpp"
#include "fa_04_checks.hpp"
#include "worldgen/core/sha256.hpp"

namespace {

std::vector<std::string> golden_lines() {
    std::ifstream in(history_test::source_root() / "worldgen" / "tests" / "golden" / "fa-04-orders.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing golden/fa-04-orders.txt");
    std::vector<std::string> out;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line[0] != '#') out.push_back(line);
    }
    return out;
}
std::map<std::string, std::string> tagged(const std::string& tag) {   // `<tag> <name> <rest>` -> name: rest
    std::map<std::string, std::string> m;
    for (const std::string& l : golden_lines()) {
        if (l.rfind(tag + " ", 0) != 0) continue;
        const std::string rest = l.substr(tag.size() + 1);
        const std::size_t sp = rest.find(' ');
        m[rest.substr(0, sp)] = rest.substr(sp + 1);
    }
    return m;
}
std::string one_line(const std::string& tag) {
    for (const std::string& l : golden_lines()) {
        if (l.rfind(tag + " ", 0) == 0) return l.substr(tag.size() + 1);
    }
    return "<none>";
}
std::string lines_hash(const std::vector<std::string>& xs) {
    std::string s;
    for (const std::string& x : xs) s += x + "\n";
    return worldgen::sha256_hex(s);
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-04 20: the formula vectors of the port equal the reference's") {
    const auto want = tagged("vector");
    const auto got = fa04_f::vectors();
    CHECK(want.size() == got.size());
    for (const auto& [name, lines] : got) {
        CAPTURE(name);
        REQUIRE(want.count(name) == 1U);
        std::string w = want.at(name);
        CHECK(w == std::to_string(lines.size()) + " " + lines_hash(lines));
        if (w != std::to_string(lines.size()) + " " + lines_hash(lines)) {
            std::string dump;
            for (const std::string& l : lines) dump += "\n  " + l;
            MESSAGE("port lines of " << name << ":" << dump);
        }
    }
}

TEST_CASE("FA-04 20: the streams, kinds, salience and templates lines") {
    std::string s;
    for (const std::string& x : fa04api::streams()) s += (s.empty() ? "" : " ") + x;
    CHECK(one_line("streams") == s);
    std::string k;
    for (const auto& [id, key] : fa04api::new_kinds()) k += (k.empty() ? "" : " ") + std::to_string(id) + "=" + key;
    CHECK(one_line("kinds") == k);
    std::string sal;
    for (const auto& [id, v] : fa04api::salience()) sal += (sal.empty() ? "" : " ") + std::to_string(id) + "=" + std::to_string(v);
    CHECK(one_line("salience") == sal);
    const auto t = tagged("template");
    for (const auto& [id, text] : fa04api::templates()) {
        CAPTURE(id);
        REQUIRE(t.count(std::to_string(id)) == 1U);
        CHECK(t.at(std::to_string(id)) == worldgen::sha256_hex(text));
    }
    CHECK(fa04api::streams().size() == 6U);
    CHECK(fa04api::STREAMS_SPEC == 152 + 6 + 3 + 1 + 2 + 1);   // P6-04a 11: derive.sites.prize;   // P6-04 11: derive.sites.place and .layout;   // P6-03 12: derive.routes.wander   // P6-02 10.1: three road streams
}

TEST_CASE("FA-04 20: the fixture files are the ones the golden file was written with") {
    const auto f = tagged("fixture");
    for (const char* name : {"orders-small", "orders-forced", "zero"}) {
        CAPTURE(name);
        std::ifstream in(fa04api::orders_dir() / (std::string(name) + ".toml"), std::ios::binary);
        REQUIRE(in.good());
        std::ostringstream s;
        s << in.rdbuf();
        REQUIRE(f.count(name) == 1U);
        CHECK(f.at(name) == worldgen::sha256_hex(s.str()));
    }
}

TEST_CASE("FA-04 20: every world case of the golden file is recorded") {
    std::int64_t n = 0, pending = 0;
    for (const std::string& l : golden_lines()) {
        if (l.rfind("case ", 0) != 0) continue;
        ++n;
        if (l.find(" PENDING") != std::string::npos) ++pending;
    }
    CHECK(n == 9);
    CHECK(pending == 0);
}

}  // TEST_SUITE
