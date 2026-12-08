// Part b of history_figures_p504a_test.cpp (a split of the CTest entry, 2026-12-01): the figures-small case, whole TEST_CASEs moved with the helpers they
// use; no case changed.

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "p5_03_relations_runs.hpp"
#include "p5_04a_api.hpp"
#include "p5_04a_checks.hpp"
#include "p5_06_figures_runs.hpp"

namespace {

namespace db = worldgen::db;
namespace wd = worldgen::data;

struct Result {
    std::vector<std::string> violations;
    std::int64_t towers = 0, ended = 0, quiet_heroes = 0;
};

Result check(const std::string& path, const wd::ContentSet& content) {
    const db::WorldReader r = chrono_test::open_world(path);
    const p503check::World w = p503check::world_of_file(r, content);
    const std::int64_t width = std::stoll(r.meta("param.map_size").value_or("0"));
    Result out;
    out.violations = p504a_check::figure_violations(w, chrono_test::rows_of(r, "book"), width,
                                                    p504a_check::tuning_of(content));
    for (const auto& s : w.rows.t.site) {
        if (s.at(2).integer != 4) continue;
        ++out.towers;
        if (s.at(11).type != db::ValueType::null) ++out.ended;
    }
    const p504check::Rows rows(w);
    for (const std::int64_t h : rows.of("hero_rose")) out.quiet_heroes += rows.value(h, "quiet") > 0 ? 1 : 0;
    return out;
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("P5-04a 21.4: figures-small: the invariants hold and some tower or library ends") {
    P504A_REQUIRE_INTEGRATED();
    std::int64_t ended = 0;
    for (const std::uint64_t seed : {42U, 0U, 3U}) {
        CAPTURE(seed);
        const Result x = check(p506run::generated(seed, 512, p506run::figures_small(), "small"), p506run::figures_small());
        CHECK(x.violations == std::vector<std::string>{});
        ended += x.ended;
    }
    CHECK(ended > 0);
}

}  // TEST_SUITE
