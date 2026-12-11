#pragma once

// P6-02 (docs/specs/p6-02-roads-passes-sea.md r2) 19.2 item 13: the checks every property world of the four parts
// and the two slow suites runs: both readers accept the world (13.2), the port's R1 to R13 find nothing, the row
// invariants of 16 hold (items 1, 3, 5, 7a in its property form, 8 on shipped worlds, I0 on zero), and every
// invariant of P5-02 to FA-05 holds as amended (16 item 10: FA-05's property check with its earlier stages).

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../history_report_checks.hpp"
#include "fa_05_checks.hpp"
#include "p3_04_engine_api.hpp"
#include "p6_02_checks.hpp"
#include "worldgen/history/digest.hpp"

namespace p602_prop {

using p508_check::I;
using p508_check::S;
using std::int64_t;

// race id -> gate_defense_permille of the content's race records (absent = 0, 10.2)
inline std::map<int64_t, int64_t> gate_races(const p602_check::World& W, const worldgen::data::ContentSet& content) {
    std::map<std::string, int64_t> by_key;
    for (const worldgen::data::KindContent& k : content.kinds) {
        if (k.kind != "race") continue;
        for (const worldgen::data::Definition& d : k.definitions) {
            const worldgen::data::Value* v = d.record.find("gate_defense_permille");
            by_key[d.id] = v == nullptr ? 0 : v->as_int();
        }
    }
    std::map<int64_t, int64_t> out;
    for (const auto& [id, r] : W.f.x.race) out[id] = by_key.count(S(*r, 1)) != 0U ? by_key.at(S(*r, 1)) : 0;
    return out;
}

// The witnesses a world holds (19.4: the fixtures must show every path somewhere in their seeds).
inline std::set<std::string> witnesses(const p602_check::World& W) {
    std::set<std::string> s;
    for (const int64_t e : W.of("road_built")) {
        s.insert("142");
        s.insert("142 motive " + std::to_string(W.val(e, "motive").value_or(0)));
        s.insert("142 works " + std::to_string(W.val(e, "works").value_or(0)));
        s.insert("142 opener " + std::to_string(W.val(e, "opener").value_or(-1)));   // L-R12
    }
    for (const int64_t e : W.of("pass_improved")) {
        s.insert("143");
        if (W.val(e, "capped") == 1) s.insert("143 capped");
    }
    for (const int64_t e : W.of("harbour_built")) s.insert("144 motive " + std::to_string(W.val(e, "motive").value_or(0)));
    for (const int64_t e : W.of("voyage")) s.insert(W.val(e, "peopled") == 1 ? "145 peopled" : "145 empty");
    for (const int64_t e : W.of("landfall")) {
        (void)e;
        s.insert("146");
    }
    for (const int64_t e : W.of("sea_route_opened")) {
        (void)e;
        s.insert("147");
    }
    for (const int64_t e : W.of("road_abandoned")) {
        s.insert("148 reason " + std::to_string(W.val(e, "reason").value_or(-1)) + " way " +
                 std::to_string(W.val(e, "way").value_or(-1)));
    }
    for (const int64_t e : W.of("trade_broken")) {   // L-R15
        if (W.val(e, "reason") != 2) continue;
        bool road = false;
        for (const int64_t c : W.causes(e)) road = road || W.key(c) == "road_abandoned";
        s.insert(road ? "73 reason 2 citing a road ending" : "73 reason 2 citing none");
    }
    std::set<int64_t> forced;
    for (const char* k : {"battle", "allied_battle", "battle_led"}) {
        for (const int64_t e : W.of(k)) {
            if (W.val(e, "landing") == 1) s.insert("landing");
            const int64_t g = W.val(e, "gate").value_or(0);
            if (g > 0) s.insert("gate " + std::to_string(g));
            if (g == 3 || g == 4) forced.insert(e);
        }
    }
    for (const int64_t e : W.of("siege")) {
        for (const int64_t c : W.causes(e)) {
            if (forced.count(c) != 0U) s.insert("siege after a forced gate");
        }
    }
    for (const char* k : {"became_village", "became_town", "became_city"}) {
        for (const int64_t e : W.of(k)) {
            for (const int64_t c : W.causes(e)) {
                if (W.key(c) == "road_built" || W.key(c) == "sea_route_opened") s.insert("promotion by a route");
            }
        }
    }
    return s;
}
inline std::string joined(const std::set<std::string>& s) {
    std::string out;
    for (const std::string& x : s) out += " [" + x + "]";
    return out;
}

// Round four, L-R10 and L-R11 on the rendered text: no report line at either level holds a doubled or dangling comma
// (",,", ",." or " ,"), and every pass_improved names both its regions, in participant order, as they were called at
// the event ("the pass between A and B").
inline void lr_text_checks(const std::string& path, const worldgen::db::WorldReader& r, const p602_check::World& W) {
    for (const auto level : {worldgen::inspect::HistoryLevel::summary, worldgen::inspect::HistoryLevel::full}) {
        const std::string text = hrtest::report_of(path, level);
        std::istringstream in(text);
        std::string line;
        int bad = 0;
        while (std::getline(in, line)) {
            if (line.find(",,") != std::string::npos || line.find(",.") != std::string::npos ||
                line.find(" ,") != std::string::npos) {
                if (++bad <= 3) MESSAGE("L-R10: " << line);
            }
        }
        CHECK_MESSAGE(bad == 0, "L-R10: " << bad << " report lines with a doubled or dangling comma");
    }
    const worldgen::history::HistoryView v = eng::load_view_or_fail(r);
    for (const int64_t e : W.of("pass_improved")) {
        const auto rs = W.role(e, "region");
        REQUIRE(rs.size() == 2U);
        const std::string* a = v.region_name_at_event(rs[0], e);
        const std::string* b = v.region_name_at_event(rs[1], e);
        REQUIRE((a != nullptr && b != nullptr));
        const std::string text = worldgen::history::render_event(v, e);
        // a name's leading "The" is written "the" mid-sentence (P3-08)
        const auto mid = [](const std::string& n) { return n.rfind("The ", 0) == 0 ? "t" + n.substr(1) : n; };
        CHECK_MESSAGE(text.find("the pass between " + mid(*a) + " and " + mid(*b)) != std::string::npos, "L-R11: e" << e << ": " << text);
    }
}

inline p602_check::World check_world(const std::string& path, const worldgen::data::ContentSet& content,
                                     const std::string& tuning, const std::string& label, bool earlier = true) {
    CAPTURE(label);
    (void)fa05_prop::check_world(path, content, label, earlier, tuning == "shipped");   // 16 item 10
    const worldgen::db::WorldReader r = chrono_test::open_world(path);
    const auto ve = eng::view_error(r);
    CHECK_MESSAGE(!ve.has_value(), (ve ? ve->message : std::string()));
    CHECK(worldgen::history::read_history_tables(r).ok());
    p602_check::World W = p602_check::rows_of(path);
    CHECK(p602_check::reader_problems(W) == std::vector<std::string>{});
    const auto t = p602api::tuning_of(content);
    CHECK(p602_check::violations(W, t, tuning == "shipped", gate_races(W, content)) == std::vector<std::string>{});
    CHECK(p602_check::lr_violations(W, t, gate_races(W, content)) == std::vector<std::string>{});   // round four
    lr_text_checks(path, r, W);
    MESSAGE(label << ":" << joined(witnesses(W)));
    return W;
}

// 20: the lines the reference's whole-world replay recorded for golden case `name` in golden/p6-02-roads.txt against
// the C++ world: every `stat` line against the full report's [stats] line of that key, and `table gates` (battles
// with a landing or a gate: id, landing, gate) against the rows; the other table hashes and `table history` are
// compared by the reference itself (p6_02_roads_reference.py check-world DB --tuning NAME --replay).
inline void golden_case(const std::string& name, const std::string& path, const p602_check::World& W) {
    CAPTURE(name);
    std::ifstream in(history_test::source_root() / "worldgen" / "tests" / "golden" / "p6-02-roads.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing golden/p6-02-roads.txt");
    std::vector<std::pair<std::string, std::string>> want_stat;
    std::string want_gates;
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
            continue;
        }
        if (cur != name) continue;
        if (tag == "stat") want_stat.emplace_back(a, b);
        if (tag == "table" && a == "gates") want_gates = line;
    }
    REQUIRE_MESSAGE(found, "golden/p6-02-roads.txt has no case " << name);
    REQUIRE_FALSE_MESSAGE(pending, "golden case " << name << " is PENDING");
    const auto full = hrtest::lines_of(hrtest::report_of(path, hrtest::HistoryLevel::full));
    CHECK(want_stat.size() == p602api::stats_keys().size());
    for (const auto& [k, v] : want_stat) {
        CAPTURE(k);
        CHECK(std::count(full.begin(), full.end(), k + " = " + v) == 1);
    }
    std::vector<std::string> gates;
    std::vector<int64_t> battles;
    for (const char* k : {"battle", "battle_at_pass", "allied_battle", "battle_led"}) {
        for (const int64_t e : W.of(k)) battles.push_back(e);
    }
    std::sort(battles.begin(), battles.end());
    for (const int64_t e : battles) {
        const int64_t ld = W.val(e, "landing").value_or(0), g = W.val(e, "gate").value_or(0);
        if (ld != 0 || g != 0) gates.push_back(fa05_prop::py_ints({e, ld, g}));
    }
    CHECK(want_gates == "table gates " + std::to_string(gates.size()) + " " + fa05_prop::py_hash(gates));
}

}  // namespace p602_prop
