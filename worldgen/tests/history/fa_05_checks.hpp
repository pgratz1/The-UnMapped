#pragma once

// FA-05 (docs/specs/fa-05-stage-close.md r1): the C++ port of the test writer's reference
// (worldgen/tests/reference/fa_04_orders_reference.py, the FA-05 block behind use_042(); its guild side in
// fa_03_guilds_reference.py, its vassal side in fa_01_vassalage_reference.py):
//   - fa05_f: the formula vectors of golden/fa-05-close.txt (5.1's clause, 5.3's opener, 10's windows (C1), 11's
//     nearness (C2), 6's pins P_O and P_F, 6 item 5's tribute part, 2.2's battle templates, the bounds of the two
//     fields), each line exactly as the reference prints it;
//   - fa05_check: on a world's rows, the reader checks of 13 (O8 amended, O15, the opener of 132 in G13: reading T-1,
//     V14 tightened), the invariants of 14 that rows show, 6's pins and the betrayal share of 3.3.

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "fa_04a_checks.hpp"
#include "fa_05_api.hpp"

namespace fa05_f {

using fa03_f::d;
using fa04_f::j;

inline std::int64_t clause_of(std::int64_t at_seat, std::int64_t telling) { return at_seat == 0 ? 0 : 1 + telling; }   // 5.1
inline std::int64_t opener_of(std::int64_t occasion, std::int64_t occ_year, std::int64_t year) {   // 5.3
    if (occasion == 0) return 0;
    return occ_year >= year - fa05api::OCCASION_LATE_YEARS ? occasion : occasion + 8;
}
// 10 (C1): (Y_open(c), Y_close(c)) of a realm whose race awoke in A (nullopt: never).
inline std::pair<std::int64_t, std::int64_t> window_of(std::int64_t E, std::optional<std::int64_t> A, std::int64_t op,
                                                       std::int64_t cl, bool late) {
    const auto [yo, yc] = fa04_f::windows(E, op, cl);
    if (late && A.has_value() && *A > yo) return {*A + (E - *A) * op / 1000, *A + (E - *A) * cl / 1000};
    return {yo, yc};
}
// FA-04a 1.2 item 4 with 11 (C2).
inline bool term_near(std::int64_t charge, bool hunt_seat_only, std::int64_t R, std::int64_t r,
                      const std::set<std::pair<std::int64_t, std::int64_t>>& border) {
    if (!(R == r || border.count({std::min(R, r), std::max(R, r)}) != 0U)) return false;
    return !(charge == fa04api::HUNT && hunt_seat_only && R != r);
}
struct PinEv {
    std::int64_t e = 0;
    std::string key;
    std::int64_t outcome = -1, order = 0;
};
// 6 item 3: every 139, every 136, every 138 with outcome 1, then the first 138 of each order; each while |P_O| < 12.
inline std::vector<std::int64_t> summary_pins_042(std::vector<PinEv> evs) {
    std::sort(evs.begin(), evs.end(), [](const PinEv& a, const PinEv& b) { return a.e < b.e; });
    std::vector<std::int64_t> out;
    const auto add = [&](std::int64_t e) {
        if (static_cast<std::int64_t>(out.size()) < fa05api::SUMMARY_ORDER_PINNED &&
            std::find(out.begin(), out.end(), e) == out.end()) {
            out.push_back(e);
        }
    };
    for (const char* want : {"order_bereft", "order_founded"}) {
        for (const PinEv& p : evs) {
            if (p.key == want) add(p.e);
        }
    }
    for (const PinEv& p : evs) {
        if (p.key == "order_seat_lost" && p.outcome == 1) add(p.e);
    }
    std::set<std::int64_t> seen;
    for (const PinEv& p : evs) {
        if (p.key == "order_seat_lost" && seen.insert(p.order).second) add(p.e);
    }
    return out;
}
// 6 item 4: every 130 ascending, then every 131 ascending, while |P_F| < 4.
inline std::vector<std::int64_t> faith_pins(std::vector<std::pair<std::int64_t, std::string>> evs) {
    std::sort(evs.begin(), evs.end());
    std::vector<std::int64_t> out;
    for (const char* want : {"faith_changed", "cult_uncovered"}) {
        for (const auto& [e, k] : evs) {
            if (k == want && static_cast<std::int64_t>(out.size()) < fa05api::SUMMARY_FAITH_PINNED) out.push_back(e);
        }
    }
    return out;
}
inline std::string tribute_part(std::int64_t n, std::int64_t p) {   // 6 item 5
    return "; tribute " + d(n) + (n == 1 ? " time, " : " times, ") + d(p) + (p == 1 ? " person" : " people");
}
inline std::vector<std::string> tuning_messages_042(const std::map<std::string, std::int64_t>& t) {   // 10, 11 bounds
    std::vector<std::string> out;
    for (const fa05api::Field& f : fa05api::close_fields()) {
        const auto it = t.find(f.name);
        const std::int64_t v = it == t.end() ? f.shipped : it->second;
        if (v < f.lo || v > f.hi) {
            out.push_back("history.orders " + f.name + " " + d(v) + " is outside " + d(f.lo) + " to " + d(f.hi));
        }
    }
    return out;
}
inline std::string py_keys(const std::map<std::string, std::int64_t>& m) {   // Python's repr of sorted(dict)
    std::string s = "[";
    bool first = true;
    for (const auto& kv : m) {
        s += (first ? "'" : ", '") + kv.first + "'";
        first = false;
    }
    return s + "]";
}

// 16.3: the vectors of golden/fa-05-close.txt, line for line as the reference prints them.
inline std::map<std::string, std::vector<std::string>> vectors() {
    std::map<std::string, std::vector<std::string>> v;
    for (const std::int64_t a : {0, 1}) {
        for (const std::int64_t t : {0, 1, 2}) v["clause"].push_back(d(a) + " " + d(t) + " -> " + d(clause_of(a, t)));
    }
    const std::vector<std::pair<std::int64_t, std::int64_t>> oy = {{4000, 4000}, {3901, 4000}, {3900, 4000},
                                                                   {3899, 4000}, {3801, 4000}, {0, 99},
                                                                   {0, 100},     {0, 101}};
    for (std::int64_t o = 0; o <= 8; ++o) {
        for (const auto& [a, y] : oy) {
            v["opener"].push_back(d(o) + " " + d(a) + " " + d(y) + " -> " + d(opener_of(o, a, y)));
        }
    }
    const std::vector<std::pair<std::int64_t, std::optional<std::int64_t>>> ea = {
        {6000, std::nullopt}, {6000, 0},    {6000, 1200}, {6000, 1201}, {6000, 4932},
        {6000, 5006},         {6000, 5543}, {6000, 5637}, {2000, 1500}, {12000, 11999}};
    for (const auto& [E, A] : ea) {
        for (const auto& [op, cl] : std::vector<std::pair<std::int64_t, std::int64_t>>{{200, 800}, {50, 900}, {0, 1000}}) {
            for (const std::int64_t late : {0, 1}) {
                const auto [lo, hi] = window_of(E, A, op, cl, late == 1);
                v["window_c"].push_back(d(E) + " " + (A ? d(*A) : std::string("-")) + " " + d(op) + " " + d(cl) + " " +
                                        d(late) + " -> " + d(lo) + " " + d(hi));
            }
        }
    }
    for (const std::int64_t ch : {1, 3, 6}) {
        for (const std::int64_t hs : {0, 1}) {
            for (const auto& [R, r] : std::vector<std::pair<std::int64_t, std::int64_t>>{{1, 1}, {2, 1}, {1, 2}, {3, 1}}) {
                v["term_near"].push_back(d(ch) + " " + d(hs) + " " + d(R) + " " + d(r) + " -> " +
                                         (term_near(ch, hs == 1, R, r, {{1, 2}}) ? "1" : "0"));
            }
        }
    }
    {
        std::vector<std::vector<PinEv>> cases = {
            {},
            {{5, "order_seat_lost", 0, 1}, {7, "order_seat_lost", 0, 1}, {9, "order_seat_lost", 0, 2}},
            {{1, "order_founded", -1, 1}, {2, "order_seat_lost", 1, 1}, {3, "order_seat_lost", 0, 1},
             {4, "order_bereft", -1, 2}, {6, "order_seat_lost", 0, 2}}};
        std::vector<PinEv> c4;
        for (std::int64_t i = 1; i < 12; ++i) c4.push_back({i, "order_founded", -1, i});
        c4.push_back({20, "order_seat_lost", 0, 1});
        c4.push_back({21, "order_seat_lost", 0, 2});
        cases.push_back(c4);
        std::vector<PinEv> c5;
        for (std::int64_t i = 1; i < 15; ++i) c5.push_back({i, "order_bereft", -1, i});
        cases.push_back(c5);
        for (const auto& c : cases) v["pins_042"].push_back(j(summary_pins_042(c)));
    }
    {
        using FE = std::vector<std::pair<std::int64_t, std::string>>;
        FE c3 = {{9, "faith_changed"}, {4, "faith_changed"}, {7, "faith_changed"}, {1, "cult_uncovered"},
                 {2, "cult_uncovered"}};
        FE c4;
        for (std::int64_t i = 1; i < 7; ++i) c4.emplace_back(i, "cult_uncovered");
        for (const FE& c : {FE{}, FE{{3, "cult_uncovered"}, {2, "faith_changed"}}, c3, c4}) {
            v["faith_pins"].push_back(j(faith_pins(c)));
        }
    }
    for (const std::int64_t n : {1, 2, 11}) {
        for (const std::int64_t p : {0, 1, 40}) v["tribute"].push_back(tribute_part(n, p));
    }
    for (const auto& [k, t] : fa05api::battle_templates_042()) v["battle_template"].push_back(d(k) + " " + t);
    for (const std::map<std::string, std::int64_t>& edit :
         std::vector<std::map<std::string, std::int64_t>>{{},
                                                         {{"late_window", 2}},
                                                         {{"late_window", -1}},
                                                         {{"hunt_seat_only", 2}},
                                                         {{"late_window", 0}, {"hunt_seat_only", 0}}}) {
        std::string ms;
        for (const std::string& m : tuning_messages_042(edit)) ms += (ms.empty() ? "" : " | ") + m;
        v["tuning_042"].push_back(py_keys(edit) + " -> " + ms);
    }
    return v;
}

}  // namespace fa05_f

namespace fa05_check {

using fa03_f::d;
using fa04_check::World;
using p508_check::I;
using p508_check::null_at;
using p508_check::Row;
using p508_check::S;

inline std::vector<std::int64_t> battles(const World& w) { return fa04a_check::battles(w); }
inline std::int64_t battle_of(const World& w, std::int64_t e137) { return fa04a_check::first_cause(w, e137); }
inline bool is_service_event(const std::string& k) { return k == "order_founded" || k == "order_bereft"; }

// 13 O15: the orders a battle's service-event causes name, ascending.
inline std::vector<std::int64_t> battle_orders_want(const World& w, std::int64_t b) {
    std::set<std::int64_t> os;
    for (const std::int64_t x : w.causes(b)) {
        if (is_service_event(w.key(x))) os.insert(w.one(x, "order"));
    }
    return {os.begin(), os.end()};
}
inline std::vector<std::int64_t> battle_orders(const World& w, std::int64_t b) { return w.x.w.role(b, "order"); }
inline bool o15_ok(const World& w, std::int64_t b) {
    const std::optional<std::int64_t> od = w.val(b, "ordered");
    if (!od.has_value()) return true;   // a check of a new value runs only when the catalogue has it (13)
    const std::vector<std::int64_t> want = battle_orders_want(w, b);
    return battle_orders(w, b) == want && *od == (want.empty() ? 0 : 1);
}
inline std::vector<std::string> o15_problems(const World& w) {
    std::vector<std::string> out;
    for (const std::int64_t b : battles(w)) {
        if (!o15_ok(w, b)) {
            out.push_back(fa04_check::ev_at(b) + "battle e" + d(b) + " names orders that do not match its causes");
        }
    }
    return out;
}
// 13 O8 (amended): with `clause` in the catalogue, the 137's year is its battle's and clause is 5.1's.
inline bool o8_ok_042(const World& w, std::int64_t e) {
    const std::optional<std::int64_t> cl = w.val(e, "clause");
    if (!cl.has_value()) return true;
    const std::int64_t b = battle_of(w, e);
    return w.year(e) == w.year(b) && *cl == fa05_f::clause_of(w.v(e, "at_seat"), w.v(e, "telling"));
}
inline std::vector<std::string> o8_problems_042(const World& w) {
    std::vector<std::string> out;
    for (const std::int64_t e : w.of("order_fought")) {
        if (!o8_ok_042(w, e)) out.push_back(fa04_check::ev_at(e) + "order_fought e" + d(e) + " and its battle disagree");
    }
    return out;
}

// FA-03a 1.1: kind key -> (class, the roles that must name the civilization); G13's qualifying causes.
inline const std::map<std::string, std::pair<std::int64_t, std::vector<std::string>>>& occ_kinds() {
    static const std::map<std::string, std::pair<std::int64_t, std::vector<std::string>>> m = {
        {"peace", {1, {"winner", "loser"}}},
        {"war_won", {1, {"winner", "loser"}}},
        {"truce", {1, {"parties"}}},
        {"sacked", {2, {"attacker", "defender"}}},
        {"settlement_captured", {2, {"attacker", "defender"}}},
        {"plague_outbreak", {3, {"civilization"}}},
        {"famine", {3, {"civilization"}}},
        {"monster_raid", {4, {"civilization"}}},
        {"settlement_overrun", {4, {"civilization"}}},
        {"divine_monster", {4, {"civilization"}}},
        {"cult_suppressed", {5, {"civilization"}}},
        {"trade_opened", {6, {"partner_a", "partner_b"}}},
        {"artifact_corrupted", {7, {"civilization"}}},
        {"tyranny", {7, {"civilization"}}},
        {"succession_disputed", {8, {"civilization"}}}};
    return m;
}
// 5.3 on rows (G13 amended, reading T-1): the opener the 132 e must hold, from its cause of class `occasion`.
inline std::int64_t opener_want(const World& w, std::int64_t e) {
    const std::int64_t o = w.v(e, "occasion");
    if (o == 0) return 0;
    const std::int64_t c = w.one(e, "civilization");
    const std::int64_t y = w.year(e).value_or(0);
    for (const std::int64_t x : w.causes(e)) {
        const auto it = occ_kinds().find(w.key(x));
        if (it == occ_kinds().end() || it->second.first != o || w.year(x).value_or(y + 1) > y) continue;
        for (const std::string& r : it->second.second) {
            const auto ids = w.x.w.role(x, r);
            if (std::find(ids.begin(), ids.end(), c) != ids.end()) return fa05_f::opener_of(o, w.year(x).value_or(0), y);
        }
    }
    return -1;   // no qualifying cause: G13 itself refuses the row
}
inline std::vector<std::string> opener_problems(const World& w) {
    std::vector<std::string> out;
    for (const std::int64_t e : w.of("guild_founded")) {
        const std::optional<std::int64_t> op = w.val(e, "opener");
        if (op.has_value() && *op != opener_want(w, e)) {
            out.push_back(fa04_check::ev_at(e) + "guild_founded e" + d(e) + " occasion " + d(w.v(e, "occasion")) +
                          " band " + d(w.v(e, "band")) + " and its causes disagree");
        }
    }
    return out;
}
// 13 V14 tightened: a 125 with motive 3 cites a 58 of the rebel's and the overlord's races with change 0.
inline std::optional<std::int64_t> race_of(const World& w, std::int64_t c) {
    const auto it = w.x.w.civ.find(c);
    if (it == w.x.w.civ.end()) return std::nullopt;
    return I(*it->second, 2);
}
inline bool v14_motive3_ok(const World& w, std::int64_t e) {
    const std::int64_t v = w.one(e, "rebel"), o = w.one(e, "overlord");
    const std::set<std::optional<std::int64_t>> want = {race_of(w, v), race_of(w, o)};
    for (const std::int64_t x : w.causes(e)) {
        if (w.key(x) != "disposition_turned" || w.v(x, "change") != 0) continue;
        const std::set<std::optional<std::int64_t>> got = {std::optional<std::int64_t>(w.one(x, "race_a")),
                                                           std::optional<std::int64_t>(w.one(x, "race_b"))};
        if (got == want) return true;
    }
    return false;
}
inline std::vector<std::string> v14_problems(const World& w) {
    std::vector<std::string> out;
    for (const std::int64_t e : w.of("vassal_rebelled")) {
        if (w.v(e, "motive") == 3 && !v14_motive3_ok(w, e)) {
            out.push_back(fa04_check::ev_at(e) + "vassal_rebelled motive 3 and its cause disagree");
        }
    }
    return out;
}
// 13 on rows: every new or amended condition (FA-04a's merged checks are fa04a_check::reader_problems).
inline std::vector<std::string> reader_problems(const World& w) {
    std::vector<std::string> out = fa04a_check::reader_problems(w);
    for (const auto& ms : {o8_problems_042(w), o15_problems(w), opener_problems(w), v14_problems(w)}) {
        for (const std::string& m : ms) {
            if (std::find(out.begin(), out.end(), m) == out.end()) out.push_back(m);
        }
    }
    return out;
}

// 6 items 3, 4 on rows.
inline std::vector<std::int64_t> summary_pins(const World& w) {
    std::vector<fa05_f::PinEv> evs;
    for (const char* k : {"order_bereft", "order_founded", "order_seat_lost"}) {
        for (const std::int64_t e : w.of(k)) {
            evs.push_back({e, k, std::string(k) == "order_seat_lost" ? w.v(e, "outcome") : -1, w.one(e, "order")});
        }
    }
    return fa05_f::summary_pins_042(evs);
}
inline std::vector<std::int64_t> faith_pins(const World& w) {
    std::vector<std::pair<std::int64_t, std::string>> evs;
    for (const char* k : {"faith_changed", "cult_uncovered"}) {
        for (const std::int64_t e : w.of(k)) evs.emplace_back(e, k);
    }
    return fa05_f::faith_pins(evs);
}
// 3.3: (betrayed, closed).
inline std::pair<std::int64_t, std::int64_t> betrayal_share(const World& w) {
    std::int64_t closed = 0, betrayed = 0;
    for (const Row* q : w.x.rel) {
        if (S(*q, 4) != "alliance" || null_at(*q, 8) || I(*q, 8) == 0) continue;
        ++closed;
        betrayed += w.key(I(*q, 8)) == "alliance_betrayed" ? 1 : 0;
    }
    return {betrayed, closed};
}
// The order of fa<o>'s master M(o, Y) from rows (FA-04 1; the reference's Rows.master_at).
inline std::int64_t master_at(const World& w, std::int64_t o, std::int64_t y) {
    std::int64_t last = 0;
    for (const char* k : {"order_founded", "order_master"}) {
        for (const std::int64_t e : w.of(k)) {
            if (w.one(e, "order") == o && w.year(e).value_or(y + 1) <= y) last = std::max(last, e);
        }
    }
    if (last == 0) return 0;
    const std::int64_t f = w.one(last, w.key(last) == "order_founded" ? "founder" : "figure");
    const Row* fr = w.fig(f);
    if (fr == nullptr) return 0;
    return (null_at(*fr, 10) || I(*fr, 10) > y) ? f : 0;
}

// 14 on rows: items 1 (year, a greater id, no 137 in a quiet step), 2 (O15), 4, 8 (budget), 9 (C1), 10 (C2).
inline std::vector<std::string> violations(const World& w, const fa05api::CloseTuning& t, bool budget = true) {
    std::vector<std::string> out;
    for (const std::int64_t e : w.of("order_fought")) {
        const std::int64_t b = battle_of(w, e);
        if (w.year(e) != w.year(b) || e <= b) out.push_back("1: 137 e" + d(e) + " and its battle e" + d(b));
        if (w.x.w.quiet(e)) out.push_back("1: 137 e" + d(e) + " in a quiet step");
        if (w.val(e, "clause").has_value() && w.v(e, "clause") != fa05_f::clause_of(w.v(e, "at_seat"), w.v(e, "telling"))) {
            out.push_back("4: 137 e" + d(e) + " clause");
        }
    }
    for (const std::string& m : o15_problems(w)) out.push_back("2: " + m);
    for (const std::string& m : opener_problems(w)) out.push_back("4: " + m);
    if (budget && static_cast<std::int64_t>(w.order_events().size()) > fa05api::ORDER_EVENTS_MAX) {
        out.push_back("8: " + d(static_cast<std::int64_t>(w.order_events().size())) + " order events");
    }
    if (t.late_window == 1) {
        for (const std::int64_t e : w.of("order_founded")) {
            if (w.v(e, "record") == 1) continue;
            const std::int64_t c = w.one(e, "civilization");
            std::optional<std::int64_t> A;
            if (const auto r = race_of(w, c); r.has_value()) {
                const auto it = w.x.race.find(*r);
                if (it != w.x.race.end() && !null_at(*it->second, 10)) A = I(*it->second, 10);
            }
            const auto [lo, hi] = fa05_f::window_of(w.x.E(), A, t.open_permille, t.close_permille, true);
            const std::int64_t y = w.year(e).value_or(0);
            if (y < lo || y >= hi) {
                out.push_back("9: 136 e" + d(e) + " of c" + d(c) + " in " + d(y) + " outside [" + d(lo) + ", " + d(hi) + ")");
            }
        }
    }
    if (t.hunt_seat_only == 1) {
        for (const std::int64_t b : battles(w)) {
            for (const std::int64_t x : w.causes(b)) {
                if (!is_service_event(w.key(x))) continue;
                const std::int64_t o = w.one(x, "order");
                const auto it = w.orders.find(o);
                if (it == w.orders.end() || I(*it->second, 13) != fa04api::HUNT) continue;
                const std::int64_t r = w.x.w.ev.at(b).region;
                bool ok = false;
                for (const auto& [sid, s] : w.seats) {
                    if (w.seat_order(sid) != o || I(*s, 10) >= b || (I(*s, 12) != 0 && I(*s, 12) < b)) continue;
                    ok = ok || I(*s, 3) == r;
                }
                if (!ok) out.push_back("10: battle e" + d(b) + " cites hunt order fa" + d(o) + " away from its seat's region");
            }
        }
    }
    return out;
}

}  // namespace fa05_check

// --- FA-05 16.2 item 8: one world's checks for the property files (fa05_prop) ---------------------------------------

#include <fstream>
#include <sstream>

#include "fa_03_checks.hpp"
#include "fa_04a_property_common.hpp"
#include "worldgen/core/sha256.hpp"

namespace fa05_prop {

using fa03_f::d;
using fa04_check::World;

// Python's repr of the reference's table rows (fa_04_orders_reference.table_hash): a list of tuples of ints; a
// one-element tuple prints "(x,)".
struct PyVal {
    std::vector<std::int64_t> tuple;   // a nested tuple when `nested`
    std::int64_t x = 0;
    bool nested = false;
};
inline std::string py_tuple(const std::vector<std::string>& xs) {
    std::string s = "(";
    for (std::size_t i = 0; i < xs.size(); ++i) s += (i == 0 ? "" : ", ") + xs[i];
    return s + (xs.size() == 1U ? ",)" : ")");
}
inline std::string py_ints(const std::vector<std::int64_t>& xs) {
    std::vector<std::string> s;
    for (const std::int64_t x : xs) s.push_back(d(x));
    return py_tuple(s);
}
inline std::string py_hash(const std::vector<std::string>& rows) {
    std::string s = "[";
    for (std::size_t i = 0; i < rows.size(); ++i) s += (i == 0 ? "" : ", ") + rows[i];
    s += "]";
    return worldgen::sha256_hex(std::vector<std::uint8_t>(s.begin(), s.end()));
}
// 16.3's two tables and the betrayal line of a world, as the reference prints them.
inline std::vector<std::string> case_lines(const World& w) {
    std::vector<std::string> named, fy;
    for (const std::int64_t b : fa05_check::battles(w)) {
        if (w.val(b, "ordered").value_or(0) == 0) continue;
        named.push_back(py_tuple({d(b), py_ints(fa05_check::battle_orders(w, b)), d(w.v(b, "ordered"))}));
    }
    for (const std::int64_t e : w.of("order_fought")) {
        const std::int64_t b = fa05_check::battle_of(w, e);
        fy.push_back(py_ints({e, w.year(e).value_or(0), b, w.year(b).value_or(0)}));
    }
    const auto [bt, cl] = fa05_check::betrayal_share(w);
    return {"table battle_orders " + d(static_cast<std::int64_t>(named.size())) + " " + py_hash(named),
            "table fought_years " + d(static_cast<std::int64_t>(fy.size())) + " " + py_hash(fy),
            "betrayals " + d(bt) + " " + d(cl)};
}
// The 0.42.0 order stats: FA-04a's with order_summary_pinned by 6 item 3's rule.
inline std::vector<std::pair<std::string, std::string>> stats_all(const World& w) {
    std::vector<std::pair<std::string, std::string>> out;
    for (const auto& kv : fa04a_prop::stats_all(w)) {
        if (kv.first == "order_summary_pinned") {
            out.emplace_back(kv.first, d(static_cast<std::int64_t>(fa05_check::summary_pins(w).size())));
        } else {
            out.push_back(kv);
        }
    }
    return out;
}
inline std::string stats_line(const World& w) {
    std::string s;
    for (const auto& [k, v] : stats_all(w)) s += " " + k + "=" + v;
    const auto [bt, cl] = fa05_check::betrayal_share(w);
    return s + " betrayals=" + d(bt) + "/" + d(cl);
}
// The paths of 16.2 a world shows.
inline std::set<std::string> paths_of(const World& w) {
    std::set<std::string> seen;
    for (const std::int64_t e : w.of("order_fought")) {
        if (w.val(e, "clause").has_value()) seen.insert("137 clause " + d(w.v(e, "clause")));
    }
    for (const std::int64_t b : fa05_check::battles(w)) {
        const std::size_t n = fa05_check::battle_orders(w, b).size();
        if (n != 0U) seen.insert(w.key(b) + " naming " + (n == 1U ? std::string("one order") : std::string("orders")));
    }
    for (const std::int64_t e : w.of("guild_founded")) {
        if (w.val(e, "opener").value_or(0) > 8) seen.insert("132 stale opener");
        if (w.val(e, "opener").value_or(0) >= 1 && w.val(e, "opener").value_or(0) <= 8) seen.insert("132 fresh opener");
    }
    for (const std::int64_t e : w.of("order_fought")) {
        if (w.year(e) == std::optional<std::int64_t>(w.x.E() - 1)) seen.insert("137 in E - 1");
    }
    return seen;
}
// One world: FA-04a's checks (FA-04's and the earlier stages' when `earlier`), then 13 and 14 on rows. `budget`: 14
// item 8's hard bound (default worlds).
inline World check_world(const std::string& path, const worldgen::data::ContentSet& content, const std::string& label,
                         bool earlier = true, bool budget = false) {
    CAPTURE(label);
    World w = fa04a_prop::check_world(path, content, label, earlier, budget);
    std::vector<std::string> rp;
    for (const auto& ms : {fa05_check::o8_problems_042(w), fa05_check::o15_problems(w), fa05_check::opener_problems(w),
                           fa05_check::v14_problems(w)}) {
        rp.insert(rp.end(), ms.begin(), ms.end());
    }
    CHECK(rp == std::vector<std::string>{});
    CHECK(fa05_check::violations(w, fa05api::close_of(content), budget) == std::vector<std::string>{});
    MESSAGE(label << ":" << stats_line(w) << " order_events=" << w.order_events().size()
                  << " faith_pins=" << fa05_check::faith_pins(w).size());
    return w;
}
// 16.3: the lines the reference's whole-world replay recorded for golden case `name` in golden/fa-05-close.txt
// against the C++ world (the stats, the two tables and the betrayal line; the table hashes of FA-04a's lines and
// `table history` are compared by the reference itself: check-world --replay).
inline void golden_case(const std::string& name, const World& w) {
    CAPTURE(name);
    std::ifstream in(history_test::source_root() / "worldgen" / "tests" / "golden" / "fa-05-close.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing golden/fa-05-close.txt");
    std::map<std::string, std::string> want_stat;
    std::vector<std::string> want_lines;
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
        if (tag == "stat") want_stat[a] = line.substr(line.find(' ', 5) + 1);
        if ((tag == "table" && (a == "battle_orders" || a == "fought_years")) || tag == "betrayals") want_lines.push_back(line);
    }
    REQUIRE_MESSAGE(found, "golden/fa-05-close.txt has no case " << name);
    REQUIRE_FALSE_MESSAGE(pending, "golden case " << name << " is PENDING");
    const auto got = stats_all(w);
    CHECK(got.size() == want_stat.size());
    for (const auto& [k, v] : got) {
        CAPTURE(k);
        REQUIRE(want_stat.count(k) == 1U);
        CHECK(want_stat.at(k) == v);
    }
    CHECK(case_lines(w) == want_lines);
}
inline void same_tables(const std::string& a, const std::string& b) { fa04a_prop::same_tables(a, b); }

}  // namespace fa05_prop
