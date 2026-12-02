// Part b of history_figures_property_test.cpp (a split of the CTest entry, 2026-12-01): the figures-small cases and determinism, whole TEST_CASEs moved with the helpers they
// use; no case changed.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "p5_03_relations_runs.hpp"
#include "p5_06_figures_api.hpp"
#include "p5_06_figures_checks.hpp"
#include "p5_06_figures_runs.hpp"

namespace {

namespace db = worldgen::db;
using p506run::figures_small;
using p506run::generated;

std::string counts_line(const p506check::World& w) {
    std::string out;
    for (const auto& [k, n] : p506check::figure_kind_counts(w)) out += (out.empty() ? "" : ", ") + k + " " + std::to_string(n);
    return out;
}

void check_world(const std::string& path, const std::string& label) {
    CAPTURE(label);
    const db::WorldReader r = chrono_test::open_world(path);
    const p506check::World w = p506check::world_of_file(r);
    CHECK(p506check::violations(w) == std::vector<std::string>{});
    MESSAGE(label << ": " << w.figs.size() << " figures; " << counts_line(w));
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("P5-06 18.3: figures-small: every kind of 79 to 92 happens, regnal numbers reach III; the invariants hold") {
    P506_REQUIRE_INTEGRATED();
    std::map<std::string, std::int64_t> seen;
    std::int64_t regnal_max = 0;
    for (const std::uint64_t seed : {42U, 0U, 3U}) {
        const std::string path = generated(seed, 512, figures_small(), "small");
        check_world(path, "figures-small seed " + std::to_string(seed));
        const db::WorldReader r = chrono_test::open_world(path);
        const p506check::World w = p506check::world_of_file(r);
        for (const auto& [k, n] : p506check::figure_kind_counts(w)) seen[k] += n;
        for (const auto& [id, f] : w.figs) regnal_max = std::max(regnal_max, f.regnal);
    }
    for (const auto& [k, n] : seen) {
        CAPTURE(k);
        CHECK(n > 0);
    }
    CHECK(regnal_max == 3);   // regnal_max 3 is the highest number (6.14)
}

TEST_CASE("P5-06 14: determinism: a world twice gives the same file; one and four threads") {
    P506_REQUIRE_INTEGRATED();
    const std::string a = generated(5, 512, figures_small(), "det-a");
    const std::string b = generated(5, 512, figures_small(), "det-b");
    CHECK(dbtest::read_file(a) == dbtest::read_file(b));
    const std::string four = generated(5, 512, figures_small(), "det-4", 0, 4);
    CHECK(dbtest::read_file(a) == dbtest::read_file(four));
}

}  // TEST_SUITE
