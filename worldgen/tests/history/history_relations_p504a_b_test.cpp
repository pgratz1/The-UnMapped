// Part b of history_relations_p504a_test.cpp (a split of the CTest entry, 2026-12-01): the relations-small case, whole TEST_CASEs moved with the helpers they
// use; no case changed.

#include <doctest/doctest.h>

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "p5_03_relations_runs.hpp"
#include "p5_04a_api.hpp"
#include "p5_04a_checks.hpp"
#include "p5_06_figures_runs.hpp"

namespace {

namespace db = worldgen::db;
namespace wd = worldgen::data;
using p503api::V;

const wd::ContentSet& relations_small_028() {
    static const wd::ContentSet c =
        p503api::with_history(p503api::relations_small_content(), "relations", {{"turn_cooldown_years", V(0)}});
    return c;
}

std::vector<std::string> violations(const std::string& path, const wd::ContentSet& content) {
    const db::WorldReader r = chrono_test::open_world(path);
    return p504a_check::relation_violations(p503check::world_of_file(r, content), p504a_check::tuning_of(content));
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("P5-04a 7.1, 14.2: relations-small at 0.28.0: every change 0 to 3 happens; the invariants hold") {
    P504A_REQUIRE_INTEGRATED();
    std::set<std::int64_t> changes;
    for (const std::uint64_t seed : {1U, 2U, 3U, 4U}) {
        CAPTURE(seed);
        const std::string path = p506run::generated(seed, 512, relations_small_028(), "rel-small-028");
        CHECK(violations(path, relations_small_028()) == std::vector<std::string>{});
        const db::WorldReader r = chrono_test::open_world(path);
        const auto cov = p504a_check::value_coverage(p503check::world_of_file(r, relations_small_028()));
        if (const auto it = cov.find("disposition_turned.change"); it != cov.end()) {
            changes.insert(it->second.begin(), it->second.end());
        }
    }
    CHECK(changes == std::set<std::int64_t>{0, 1, 2, 3});
}

}  // TEST_SUITE
