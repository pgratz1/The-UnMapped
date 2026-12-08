// Shared helpers of the P5-11a property tests (history_artifacts_p511a_property_b_test.cpp and _c_test.cpp): the
// world checks, the golden file reader and the golden case check. Split out of the b file at P5-11a integration
// part 2 (its debug time was 897 s under four jobs; the two halves are the CTest entries artifacts-p511a-property-b
// and -c).
#pragma once


#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "../p3_01_history_support.hpp"
#include "p3_04_engine_api.hpp"
#include "p3_04_engine_support.hpp"
#include "p5_03_relations_runs.hpp"
#include "p5_11_property_common.hpp"
#include "p5_11a_checks.hpp"

#include <doctest/doctest.h>

namespace p511a_prop {


namespace fs = std::filesystem;

inline void check_world(const std::string& path, const worldgen::data::ContentSet& content, const std::string& label) {
    CAPTURE(label);
    artifacts_prop::check_world(path, content, label);
    const p511_check::World w = artifacts_prop::rows_of(path);
    CHECK(p511a_check::violations(w, p511a_check::tuning_of(content)) == std::vector<std::string>{});
}
inline std::string stats_line(const p511_check::World& w) {
    std::string s;
    for (const auto& [k, v] : p511a_check::stats(w)) s += " " + k + "=" + std::to_string(v);
    return s;
}

inline const char* const HISTORY_TABLES[] = {"event", "event_participant", "event_cause", "event_value", "civilization",
                                      "settlement", "relation", "site", "monster", "figure", "faction", "artifact",
                                      "artifact_holding", "region_control"};

struct GCase {
    std::string name, data;
    std::uint64_t seed = 0;
    std::int64_t size = 0;
    std::map<std::string, std::string> tables;
    std::vector<std::pair<std::string, std::int64_t>> stats;
};
inline fs::path golden_path() { return history_test::source_root() / "worldgen" / "tests" / "golden" / "p5-11a-followups.txt"; }
inline std::vector<GCase> golden() {
    std::vector<GCase> out;
    std::ifstream f(golden_path(), std::ios::binary);
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream s(line);
        std::string head;
        s >> head;
        if (head == "case") {
            GCase c;
            s >> c.name >> c.seed >> c.size >> c.data;
            out.push_back(c);
        } else if (head == "table" && !out.empty()) {
            std::string t, hx;
            s >> t >> hx;
            out.back().tables[t] = hx;
        } else if (head == "stat" && !out.empty()) {
            std::string k;
            std::int64_t v = 0;
            s >> k >> v;
            out.back().stats.emplace_back(k, v);
        }
    }
    return out;
}
inline void check_golden_case(const GCase& c) {
    CAPTURE(c.name);
    const bool small = c.data == "artifacts-small-a";
    const std::string path = small ? p511aapi::generated(c.seed, c.size, p511aapi::artifacts_small_a(), "small-a")
                                   : p503run::world_path(c.seed, c.size);
    const p511_check::World w = artifacts_prop::rows_of(path);
    const auto e119 = w.of("artifact_cast_out");
    const std::set<std::int64_t> ids(e119.begin(), e119.end());
    std::vector<eng::Row> ev, cs;
    for (const auto& r : w.base.rows("event")) {
        if (ids.count(p511_check::I(r, 0)) != 0U) ev.push_back(r);
    }
    for (const auto& r : w.base.rows("event_cause")) {
        if (ids.count(p511_check::I(r, 0)) != 0U) cs.push_back(r);
    }
    CHECK(engine_test::table_hash(engine_test::columns_of("event"), ev) == c.tables.at("event_119"));
    CHECK(engine_test::table_hash(engine_test::columns_of("event_cause"), cs) == c.tables.at("event_cause_119"));
    CHECK(p511a_check::stats(w) == c.stats);
}


}  // namespace p511a_prop
