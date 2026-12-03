#pragma once

// Shared helpers of the FA-02 property tests (history_faiths_property_{a,b}_test.cpp; spec docs/specs/fa-02-faiths.md
// r2, test 17.2 item 14): one world's checks (both readers; F1 to F10 and the invariants of 15 on rows; item 11's
// earlier invariants through FA-01's, FA-01a's and P5-11b's property checks), the paths a world shows, and the table
// comparison of the thread and resume cases.

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "fa_01a_checks.hpp"
#include "fa_02_checks.hpp"
#include "p3_04_engine_api.hpp"
#include "p5_11b_property_common.hpp"
#include "worldgen/history/digest.hpp"

namespace fa02_prop {

inline std::string stats_line(const fa02_check::World& w) {
    std::string s;
    for (const auto& [k, v] : fa02_check::stats(w)) s += " " + k + "=" + std::to_string(v);
    return s;
}
inline std::set<std::string> paths_of(const fa02_check::World& w) {
    std::set<std::string> seen;
    for (const auto& [k, v] : fa02_check::stats(w)) {
        if (v > 0) seen.insert(k);
    }
    for (const std::int64_t e : w.of("faith_changed")) seen.insert("faith_changed overlord " + std::to_string(w.val(e, "overlord")));
    for (const std::int64_t e : w.of("cult_uncovered")) seen.insert("refuge " + std::to_string(w.val(e, "refuge")));
    return seen;
}
// 17.2 item 14: invariants 1 to 9 on rows (10 is the I0 case; 11 through the earlier stages' checks).
inline fa02_check::World check_world(const std::string& path, const worldgen::data::ContentSet& content,
                                     const std::string& label, bool earlier = true) {
    CAPTURE(label);
    const worldgen::db::WorldReader r = chrono_test::open_world(path);
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(worldgen::history::read_history_tables(r).ok());
    fa02_check::World w = fa02_check::rows_of(path);
    CHECK(fa02_check::reader_problems(w) == std::vector<std::string>{});
    CHECK(fa02_check::violations(w, fa02_check::limits_of(content)) == std::vector<std::string>{});
    if (earlier) {   // 15 item 11 (the earlier checks as amended: integration amends them where FA-02 changes a rule)
        const fa01_check::World v = fa01_check::rows_of(path);
        CHECK(fa01_check::reader_problems(v) == std::vector<std::string>{});
        CHECK(fa01a_check::reader_problems(v) == std::vector<std::string>{});
        p511b_prop::check_world(path, content, label);
    }
    MESSAGE(label << ":" << stats_line(w));
    return w;
}
inline void same_tables(const std::string& a, const std::string& b) {
    for (const char* t : p511b_prop::HISTORY_TABLES) {
        CAPTURE(t);
        CHECK(chrono_test::rows_of(chrono_test::open_world(a), t) == chrono_test::rows_of(chrono_test::open_world(b), t));
    }
}

}  // namespace fa02_prop
