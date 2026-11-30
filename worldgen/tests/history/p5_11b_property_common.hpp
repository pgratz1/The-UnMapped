// Shared helpers of the P5-11b property tests (history_artifacts_p511b_property_a_test.cpp, _b_ and _c_): the world
// checks (P5-11's and P5-11a's as amended, and 11 of P5-11b on rows), the paths a sample shows, the stats line, and
// the golden file reader of p5-11b-dark-deed.txt (written by the reference at integration).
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
#include "p5_11b_checks.hpp"

#include <doctest/doctest.h>

namespace p511b_prop {

namespace fs = std::filesystem;

// 11 items 1, 3 to 5, 7's deaths and 8 on rows.
inline void check_world(const std::string& path, const worldgen::data::ContentSet& content, const std::string& label) {
    CAPTURE(label);
    artifacts_prop::check_world(path, content, label);
    const p511_check::World w = artifacts_prop::rows_of(path);
    CHECK(p511a_check::violations(w, p511a_check::tuning_of(content)) == std::vector<std::string>{});
    CHECK(p511b_check::violations(w, p511b_check::tuning_of(content)) == std::vector<std::string>{});
}
inline std::string stats_line(const p511_check::World& w) {
    std::string s;
    for (const auto& [k, v] : p511b_check::stats(w)) s += " " + k + "=" + std::to_string(v);
    return s;
}
inline std::set<std::string> paths_of(const p511_check::World& w) {
    std::set<std::string> seen;
    const auto de = p511b_check::deed_events(w);
    for (const auto& [e, x] : de) {
        const std::int64_t d = w.val(e, "deed");
        if (d >= 1 && d <= 7) seen.insert("deed " + p511bapi::deed_words()[static_cast<std::size_t>(d - 1)]);
        if (x == 0) continue;
        if (d == 6) seen.insert(w.val(x, "driven") == 3 ? "deed exile of a general" : "deed exile of a hero");
        if (d == 2) seen.insert("deed claim kind " + w.key(x));
        if (w.base.quiet(e)) seen.insert("deed in a quiet step");
        if (d == 1) {
            for (const auto& [y, ev] : w.base.ev) {
                if (!p511b_check::has(ev.causes, x)) continue;
                const std::string k = w.key(y);
                if (k == "general_appointed" && w.year(y) == w.year(x)) seen.insert("deed war general appointed");
                if (k == "ally_joined_war") seen.insert("deed war call joined");
                if (k == "alliance_betrayed") seen.insert("deed war betrays an ally");
                if (k == "battle_led" || k == "battle" || k == "siege") seen.insert("deed war fought");
            }
        }
    }
    for (const std::int64_t e : w.of("artifact_corrupted")) {
        for (const std::int64_t x : w.causes(e)) {
            if (w.key(x) == "cult_adopted" && w.val(e, "deed") > 0) seen.insert("deed of a faith corruption");
        }
    }
    for (const std::int64_t e : w.of("tyranny")) seen.insert(w.val(e, "act") <= 2 ? "tyranny act 1 or 2" : "tyranny act 3 or 4");
    return seen;
}

inline const char* const HISTORY_TABLES[] = {"event", "event_participant", "event_cause", "event_value", "civilization",
                                             "settlement", "relation", "site", "monster", "figure", "faction",
                                             "artifact", "artifact_holding", "region_control"};

struct GCase {
    std::string name, data;
    std::uint64_t seed = 0;
    std::int64_t size = 0;
    std::map<std::string, std::string> tables;
    std::vector<std::pair<std::string, std::int64_t>> stats;
};
inline fs::path golden_path() { return history_test::source_root() / "worldgen" / "tests" / "golden" / "p5-11b-dark-deed.txt"; }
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
// A golden world case: the events 117 and their deed events, their values and causes, hashed as the reference does.
inline void check_golden_case(const GCase& c) {
    CAPTURE(c.name);
    const bool is_small = c.data == "artifacts-small";
    const std::string path = is_small ? p511bapi::generated(c.seed, c.size, p511bapi::artifacts_small(), "small")
                                   : p503run::world_path(c.seed, c.size);
    const p511_check::World w = artifacts_prop::rows_of(path);
    std::set<std::int64_t> ids;
    for (const auto& [e, x] : p511b_check::deed_events(w)) {
        ids.insert(e);
        if (x != 0) ids.insert(x);
    }
    for (const std::int64_t e : w.of("artifact_corrupted")) ids.insert(e);
    std::vector<eng::Row> ev, vs, cs;
    for (const auto& r : w.base.rows("event")) {
        if (ids.count(p511_check::I(r, 0)) != 0U) ev.push_back(r);
    }
    for (const auto& r : w.base.rows("event_value")) {
        if (ids.count(p511_check::I(r, 0)) != 0U) vs.push_back(r);
    }
    for (const auto& r : w.base.rows("event_cause")) {
        if (ids.count(p511_check::I(r, 0)) != 0U) cs.push_back(r);
    }
    CHECK(engine_test::table_hash(engine_test::columns_of("event"), ev) == c.tables.at("event_deed"));
    CHECK(engine_test::table_hash(engine_test::columns_of("event_value"), vs) == c.tables.at("event_value_deed"));
    CHECK(engine_test::table_hash(engine_test::columns_of("event_cause"), cs) == c.tables.at("event_cause_deed"));
    CHECK(p511b_check::stats(w) == c.stats);
}

}  // namespace p511b_prop
