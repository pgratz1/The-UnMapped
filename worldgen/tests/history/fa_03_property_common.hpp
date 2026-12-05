#pragma once

// Shared helpers of the FA-03 property tests (history_guilds_property_{a,b,c,d}_test.cpp; spec
// docs/specs/fa-03-guilds.md r1, test 18.2 item 17): one world's checks (both readers; G1 to G12, the invariants of 15
// on rows, the draw-level replay of reading F-T1; 15 item 11 through FA-02's property checks, which run FA-01's,
// FA-01a's and P5-11b's), the paths a world shows, and the table comparison of the thread and resume cases.

#include <doctest/doctest.h>

#include <cstdint>
#include <fstream>
#include <map>
#include <sstream>
#include <set>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "fa_02_property_common.hpp"
#include "fa_03_checks.hpp"
#include "p3_04_engine_api.hpp"
#include "worldgen/history/digest.hpp"

namespace fa03_prop {

inline std::string stats_line(const fa03_check::World& w) {
    std::string s;
    for (const auto& [k, v] : fa03_check::stats(w)) s += " " + k + "=" + v;
    return s;
}
// The paths of 18.2 a world shows: fits, hows, motives, house-move hows and opened, renegades.
inline std::set<std::string> paths_of(const fa03_check::World& w) {
    std::set<std::string> seen;
    for (const std::int64_t e : w.of("guild_founded")) {
        seen.insert("fit " + fa03api::fit_keys().at(static_cast<std::size_t>(w.val(e, "fit"))));
        if (w.val(e, "renegade") == 1) seen.insert("renegade");
    }
    for (const std::int64_t e : w.of("chapter_opened")) {
        seen.insert("how " + std::to_string(w.val(e, "how")));
        if (w.val(e, "how") == 1) seen.insert("link " + std::to_string(w.val(e, "link")));
    }
    for (const std::int64_t e : w.of("guild_driven_out")) seen.insert("motive " + std::to_string(w.val(e, "motive")));
    for (const std::int64_t e : w.of("guild_house_moved")) {
        seen.insert("moved how " + std::to_string(w.val(e, "how")) + " opened " + std::to_string(w.val(e, "opened")));
    }
    return seen;
}
inline std::string joined(const std::set<std::string>& s) {
    std::string out;
    for (const std::string& p : s) out += " [" + p + "]";
    return out;
}
// 18.2 item 17: invariants 1 to 10 on rows (12 is the I0 case; 11 through the earlier stages' checks).
inline fa03_check::World check_world(const std::string& path, const worldgen::data::ContentSet& content,
                                     const std::string& label, bool earlier = true) {
    CAPTURE(label);
    const worldgen::db::WorldReader r = chrono_test::open_world(path);
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(worldgen::history::read_history_tables(r).ok());
    fa03_check::World w = fa03_check::rows_of(path);
    const fa03_check::Limits lim = fa03_check::limits_of(content);
    CHECK(fa03_check::reader_problems(w) == std::vector<std::string>{});
    CHECK(fa03_check::violations(w, lim) == std::vector<std::string>{});
    std::map<std::string, std::int64_t> drawn;
    CHECK(fa03_check::draw_problems(w, lim, &drawn) == std::vector<std::string>{});
    if (earlier) fa02_prop::check_world(path, content, label, true);   // 15 item 11 (as amended at integration)
    std::string ds;
    for (const auto& [k, n] : drawn) ds += " " + k + "=" + std::to_string(n);
    MESSAGE(label << ":" << stats_line(w) << " draws checked:" << ds);
    return w;
}
// 18.3 (integration part 3): the stat lines the reference's whole-world replay recorded for golden case `name` in
// golden/fa-03-guilds.txt against the C++ world's stats (the table hashes are compared by the reference itself:
// `fa_03_guilds_reference.py golden - --inputs DIR` on the C++ worlds, or `check-world --replay`).
inline void golden_case(const std::string& name, const fa03_check::World& w) {
    CAPTURE(name);
    std::ifstream in(history_test::source_root() / "worldgen" / "tests" / "golden" / "fa-03-guilds.txt",
                     std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing golden/fa-03-guilds.txt");
    std::map<std::string, std::string> want;
    bool found = false, pending = false;
    std::string line, cur;
    while (std::getline(in, line)) {
        std::istringstream l(line);
        std::string tag, a, b;
        l >> tag >> a >> b;
        if (tag == "case") {
            cur = a;
            if (a == name) {
                found = true;
                pending = b == "PENDING";
            }
        }
        if (tag == "stat" && cur == name) want[a] = b;
    }
    REQUIRE_MESSAGE(found, "golden/fa-03-guilds.txt has no case " << name);
    REQUIRE_FALSE_MESSAGE(pending, "golden case " << name << " is PENDING");
    const auto got = fa03_check::stats(w);
    CHECK(got.size() == want.size());
    for (const auto& [k, v] : got) {
        CAPTURE(k);
        REQUIRE(want.count(k) == 1U);
        CHECK(want.at(k) == v);
    }
}
inline void same_tables(const std::string& a, const std::string& b) {
    for (const char* t : p511b_prop::HISTORY_TABLES) {
        CAPTURE(t);
        CHECK(chrono_test::rows_of(chrono_test::open_world(a), t) == chrono_test::rows_of(chrono_test::open_world(b), t));
    }
    CHECK(chrono_test::rows_of(chrono_test::open_world(a), "guild_kind") ==
          chrono_test::rows_of(chrono_test::open_world(b), "guild_kind"));
}

}  // namespace fa03_prop
