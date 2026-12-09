#pragma once

#include <string_view>

#include "worldgen/version.hpp"

// Shared helpers of the FA-04a property tests (history_orders_fa04a_property_{a,b}_test.cpp; spec
// docs/specs/fa-04a-orders-in-battle.md r1, 14.2 item 14): one world's checks (FA-04's, through fa_04_property_common
// with the earlier stages', then O1 to O14 merged and the invariants of 6 that rows show, and P5-08 invariant 8 with no
// exemption), the paths a world shows, and the golden case's stats against golden/fa-04a-orders.txt.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "fa_04_property_common.hpp"
#include "fa_04a_checks.hpp"
#include "p5_08_checks.hpp"

namespace fa04a_prop {

// The 0.41.0 stats: FA-04's with order_summary_pinned by 3.2's rule, then 8 item 5's four.
inline std::vector<std::pair<std::string, std::string>> stats_all(const fa04_check::World& w) {
    std::vector<std::pair<std::string, std::string>> out;
    for (const auto& kv : fa04_check::stats(w)) {
        if (kv.first == "order_summary_pinned") {
            out.emplace_back(kv.first, std::to_string(fa04a_check::summary_pins(w).size()));
        } else {
            out.push_back(kv);
        }
    }
    for (const auto& kv : fa04a_check::stats_041(w)) out.push_back(kv);
    return out;
}
inline std::string stats_line(const fa04_check::World& w) {
    std::string s;
    for (const auto& [k, v] : stats_all(w)) s += " " + k + "=" + v;
    return s;
}
// The paths of 14.2 a world shows (6's values, the term's marks).
inline std::set<std::string> paths_of(const fa04_check::World& w) {
    std::set<std::string> seen;
    for (const std::int64_t e : w.of("order_founded")) seen.insert("war " + std::to_string(w.v(e, "war")));
    for (const std::int64_t e : w.of("order_fought")) {
        seen.insert("137 won " + std::to_string(w.v(e, "won")) + " at_seat " + std::to_string(w.v(e, "at_seat")) +
                    " decisive " + std::to_string(w.v(e, "decisive")));
    }
    for (const std::int64_t e : w.of("order_seat_lost")) seen.insert("ruin " + std::to_string(w.v(e, "ruin")));
    for (const std::int64_t e : w.of("order_master")) seen.insert("vacancy " + std::to_string(w.v(e, "vacancy")));
    for (const std::int64_t b : fa04a_check::battles(w)) {
        for (const std::int64_t c : w.causes(b)) {
            if (w.key(c) == "order_founded") seen.insert("battle cites a 136");
            if (w.key(c) == "order_bereft") seen.insert("battle cites a 139 (exile)");
        }
    }
    return seen;
}
inline std::string joined(const std::set<std::string>& s) { return fa04_prop::joined(s); }

// 14.2 item 14: the invariants of 6 and FA-04 16 on one world. `budget`: 6 item 10's hard bound (default worlds);
// otherwise the order events are reported (10.3's variants).
inline fa04_check::World check_world(const std::string& path, const worldgen::data::ContentSet& content,
                                     const std::string& label, bool earlier = true, bool budget = false) {
    CAPTURE(label);
    fa04_check::World w = fa04_prop::check_world(path, content, label, earlier, false);
    CHECK(fa04a_check::reader_problems(w) == std::vector<std::string>{});
    std::vector<std::string> v = fa04a_check::violations(w, fa04aapi::battle_of(content));
    if (!budget) {
        v.erase(std::remove_if(v.begin(), v.end(), [](const std::string& m) { return m.rfind("10:", 0) == 0; }), v.end());
    }
    CHECK(v == std::vector<std::string>{});
    {   // 6 item 9: P5-08 invariant 8 with no exemption
        const worldgen::db::WorldReader r = chrono_test::open_world(path);
        const p508_check::World pw = p508_check::world_of_file(r);
        for (const std::string& m : p508_check::violations(pw, p508_check::tuning_of(content))) {
            CHECK_MESSAGE(m.rfind("8:", 0) != 0, m);
        }
    }
    MESSAGE(label << ":" << stats_line(w) << " order_events=" << w.order_events().size());
    return w;
}
// 14.3: the stat lines the reference's whole-world replay recorded for golden case `name` in golden/fa-04a-orders.txt
// against the C++ world's stats (the table hashes are compared by the reference itself: check-world --replay).
inline void golden_case(const std::string& name, const fa04_check::World& w) {
    CAPTURE(name);
    std::ifstream in(history_test::source_root() / "worldgen" / "tests" / "golden" / "fa-04a-orders.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing golden/fa-04a-orders.txt");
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
    REQUIRE_MESSAGE(found, "golden/fa-04a-orders.txt has no case " << name);
    REQUIRE_FALSE_MESSAGE(pending, "golden case " << name << " is PENDING");
    const auto got = stats_all(w);
    CHECK(got.size() == want.size());
    for (const auto& [k, v] : got) {
        CAPTURE(k);
        REQUIRE(want.count(k) == 1U);
        // FA-05 6 item 3 (0.42.0, integration): the golden's order_summary_pinned follows FA-05's pin rule (the first
        // 138 of each order joins P_O), which this port does not know; -close-property-a checks it on the same cases
        if (k == "order_summary_pinned" && worldgen::GENERATOR_VERSION != std::string_view("0.41.0")) continue;
        CHECK(want.at(k) == v);
    }
}
inline void same_tables(const std::string& a, const std::string& b) { fa04_prop::same_tables(a, b); }

}  // namespace fa04a_prop
