// Spec FA-02 (docs/specs/fa-02-faiths.md r2) 17.3: worldgen/tests/golden/fa-02-faiths.txt, written by
// worldgen/tests/reference/fa_02_faiths_reference.py (never from C++ output):
//   - the formula vectors recomputed by fa_02_checks.hpp's port (runs before integration);
//   - the streams and kinds lines against the spec's names;
//   - per world case recorded by the reference, the stats lines against the C++ world's (after integration). The
//     table hashes of each case are compared by the reference (`golden - --inputs DIR` on the C++ worlds).

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "fa_02_checks.hpp"
#include "worldgen/core/sha256.hpp"

namespace {

std::vector<std::string> golden_lines() {
    std::ifstream in(history_test::source_root() / "worldgen" / "tests" / "golden" / "fa-02-faiths.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing golden/fa-02-faiths.txt");
    std::vector<std::string> out;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line[0] != '#') out.push_back(line);
    }
    return out;
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-02 17.3: the reference's formula vectors equal the C++ port's") {
    const auto v = fa02_f::vectors();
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
        ++seen;
    }
    CHECK(seen == static_cast<std::int64_t>(v.size()));
}

TEST_CASE("FA-02 10.1, 11.1: the golden file's streams and kinds are the spec's") {
    std::string streams = "streams", kinds = "kinds";
    for (const std::string& s : fa02api::streams()) streams += " " + s;
    for (const auto& [id, key] : fa02api::new_kinds()) kinds += " " + std::to_string(id) + "=" + key;
    const auto ls = golden_lines();
    CHECK(std::find(ls.begin(), ls.end(), streams) != ls.end());
    CHECK(std::find(ls.begin(), ls.end(), kinds) != ls.end());
}

TEST_CASE("FA-02 17.3: the C++ worlds' stats equal the reference's world cases") {
    FA02_REQUIRE_INTEGRATED();
    std::map<std::string, std::map<std::string, std::int64_t>> want;
    std::string cur;
    for (const std::string& line : golden_lines()) {
        std::istringstream in(line);
        std::string tag, a, b;
        in >> tag >> a >> b;
        if (tag == "case") cur = b == "PENDING" ? "" : a;
        if (tag == "stat" && !cur.empty()) want[cur][a] = std::stoll(b);
    }
    for (const auto& [name, stats] : want) {
        CAPTURE(name);
        // <fixture>-<seed>-<size>
        const std::size_t d2 = name.rfind('-'), d1 = name.rfind('-', d2 - 1);
        const std::string fx = name.substr(0, d1);
        const std::uint64_t seed = std::stoull(name.substr(d1 + 1, d2 - d1 - 1));
        const std::int64_t size = std::stoll(name.substr(d2 + 1));
        const auto& content = fx == "faiths-small" ? fa02api::small_content() : fx == "faiths-forced"
                                  ? fa02api::forced_content() : fx == "zero" ? fa02api::zero_content() : fa02api::shipped();
        const fa02_check::World w = fa02_check::rows_of(fa02api::generated(seed, size, content, fx));
        for (const auto& [k, v] : fa02_check::stats(w)) {
            CAPTURE(k);
            CHECK(stats.at(k) == v);
        }
    }
}

}  // TEST_SUITE
