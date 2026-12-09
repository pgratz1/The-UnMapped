#pragma once

#include <string_view>

#include "worldgen/version.hpp"

// Shared helpers of the FA-04 property tests (history_orders_property_{a,b,c,d}_test.cpp; spec
// docs/specs/fa-04-knightly-orders.md r1, 19.2 item 16): one world's checks (both readers; O1 to O13, the invariants of
// 16 on rows, the draw-level checks of streams 153, 156, 157 and 158; 16 item 15 through FA-03's property checks), the
// paths a world shows, the golden case's stats and the table comparison of the thread and resume cases.

#include <doctest/doctest.h>

#include <cstdint>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "fa_03_property_common.hpp"
#include "fa_04_checks.hpp"
#include "fa_04a_checks.hpp"

namespace fa04_prop {

// FA-04a integration: at generator 0.41.0 a world's stats are FA-04's with order_summary_pinned by FA-04a 3.2's rule,
// then FA-04a 8 item 5's four (the golden file fa-04-orders.txt is recorded at 0.41.0, reading T-A14).
inline std::vector<std::pair<std::string, std::string>> stats_041(const fa04_check::World& w) {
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
    for (const auto& [k, v] : stats_041(w)) s += " " + k + "=" + v;
    return s;
}
// The paths of 19.2 a world shows: charges, fits, the record founding, fates, seat losses, fought, masters, chapters.
inline std::set<std::string> paths_of(const fa04_check::World& w) {
    std::set<std::string> seen;
    for (const std::int64_t e : w.of("order_founded")) {
        seen.insert("charge " + fa04api::charges().at(static_cast<std::size_t>(w.v(e, "charge") - 1)));
        seen.insert("fit " + fa04api::fits().at(static_cast<std::size_t>(w.v(e, "fit"))));
        if (w.v(e, "record") == 1) seen.insert("record");
    }
    for (const std::int64_t e : w.of("order_bereft")) seen.insert("bereft outcome " + std::to_string(w.v(e, "outcome")));
    for (const std::int64_t e : w.of("order_seat_lost")) {
        seen.insert("seat lost how " + std::to_string(w.v(e, "how")) + " outcome " + std::to_string(w.v(e, "outcome")));
    }
    for (const std::int64_t e : w.of("order_fought")) {
        seen.insert("fought won " + std::to_string(w.v(e, "won")) + " at_seat " + std::to_string(w.v(e, "at_seat")));
    }
    for (const std::int64_t e : w.of("order_master")) seen.insert("master fit " + std::to_string(w.v(e, "fit")));
    if (!w.of("order_chapter").empty()) seen.insert("chapter");
    return seen;
}
inline std::string joined(const std::set<std::string>& s) {
    std::string out;
    for (const std::string& p : s) out += " [" + p + "]";
    return out;
}
// 19.2 item 16: invariants 1 to 13 on rows (14 is the I0 case; 15 through FA-03's checks, which run the earlier
// stages' when `earlier`). `shipped`: the budget of 16 item 13 (shipped tuning only, as FA-03 L-G6).
inline fa04_check::World check_world(const std::string& path, const worldgen::data::ContentSet& content,
                                     const std::string& label, bool earlier = true, bool shipped = false) {
    CAPTURE(label);
    const worldgen::db::WorldReader r = chrono_test::open_world(path);
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(worldgen::history::read_history_tables(r).ok());
    fa04_check::World w = fa04_check::rows_of(path);
    const fa04api::Tuning t = fa04api::tuning_of(content);
    CHECK(fa04_check::reader_problems(w) == std::vector<std::string>{});
    CHECK(fa04_check::violations(w, t) == std::vector<std::string>{});
    std::map<std::string, std::int64_t> drawn;
    CHECK(fa04_check::draw_problems(w, t, &drawn) == std::vector<std::string>{});
    if (shipped) CHECK(static_cast<std::int64_t>(w.order_events().size()) <= fa04api::ORDER_EVENTS_MAX);
    if (earlier) fa03_prop::check_world(path, content, label, false);   // 16 item 15 (FA-03's, as amended)
    std::string ds;
    for (const auto& [k, n] : drawn) ds += " " + k + "=" + std::to_string(n);
    MESSAGE(label << ":" << stats_line(w) << " exile_over_cap=" << fa04_check::exile_over_cap(w, t)
                  << " draws checked:" << ds);
    return w;
}
// 20: the stat lines the reference's whole-world replay recorded for golden case `name` in golden/fa-04-orders.txt
// against the C++ world's stats (the table hashes are compared by the reference itself: `fa_04_orders_reference.py
// check-world DB --tuning NAME --replay` on the C++ worlds).
inline void golden_case(const std::string& name, const fa04_check::World& w) {
    CAPTURE(name);
    std::ifstream in(history_test::source_root() / "worldgen" / "tests" / "golden" / "fa-04-orders.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing golden/fa-04-orders.txt");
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
    REQUIRE_MESSAGE(found, "golden/fa-04-orders.txt has no case " << name);
    REQUIRE_FALSE_MESSAGE(pending, "golden case " << name << " is PENDING");
    const auto got = stats_041(w);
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
inline void same_tables(const std::string& a, const std::string& b) { fa03_prop::same_tables(a, b); }

}  // namespace fa04_prop
