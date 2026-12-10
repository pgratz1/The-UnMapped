#pragma once

// FA-04a (docs/specs/fa-04a-orders-in-battle.md r1): the C++ port of the test writer's reference
// (worldgen/tests/reference/fa_04_orders_reference.py, the FA-04a block behind use_041()):
//   - fa04a_f: the formula vectors of golden/fa-04a-orders.txt (1.2's b(o) and T, 1.3's p against the built formulas,
//     1.4's decisiveness at the band edges, 2's pick, 3.1's war, 3.3's ruin, 3.4's exposure and seat choice, 3.6's
//     emblem rule and names, 3.7's vacancy, 3.2's pins, 7.1's bounds), each line exactly as the reference prints it;
//   - fa04a_check: on a world's rows, the reader checks of 11 (O7, O8, O9 and O11 as amended, O14 new) merged with
//     FA-04's O1 to O13 in 13.2's order (the first error both readers must give), the invariants of 6 that rows show
//     (items 3, 4, 5, 10), the stats of 8 item 5 and the order line's `fought` part of 8 item 2.

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "fa_04_checks.hpp"
#include "fa_04a_api.hpp"

namespace fa04a_f {

using fa03_f::d;
using fa04_f::chance_pm;
using fa04_f::j;
using fa04_f::ONE;
using fa04_f::tf;
using U = std::uint64_t;

struct BT {   // the four fields of 7.1
    std::int64_t battle = 80, seat = 70, master = 50, side_max = 200;
};
inline std::int64_t order_strength(const BT& t, bool at_seat, bool master_standing) {   // 1.2
    return t.battle + (at_seat ? t.seat : 0) + (master_standing ? t.master : 0);
}
inline std::int64_t side_term(std::int64_t side_max, const std::vector<std::int64_t>& ss) {   // 1.2
    if (side_max <= 0) return 0;
    std::int64_t s = 0;
    for (const std::int64_t x : ss) s += x;
    return std::min(side_max, s);
}
inline std::int64_t multiplier(std::int64_t skill, std::int64_t arms, std::int64_t T) { return 1000 + skill + arms + T; }
inline std::int64_t win_p(std::int64_t A, std::int64_t D, std::int64_t dv, std::int64_t mx, std::int64_t my) {   // 1.3
    const std::int64_t a2 = A * mx / 1000;
    const std::int64_t d1 = D * dv / 1000;
    const std::int64_t d2 = d1 * my / 1000;
    return a2 + d2 > 0 ? a2 * 1000 / (a2 + d2) : 500;
}
// The 0.40.0 formulas: unled (no general) and led (skill, arms per side).
inline std::int64_t built_unled(std::int64_t A, std::int64_t D, std::int64_t dv) {
    const std::int64_t D2 = D * dv / 1000;
    return A + D2 > 0 ? A * 1000 / (A + D2) : 500;
}
inline std::int64_t built_led(std::int64_t A, std::int64_t D, std::int64_t dv, std::pair<std::int64_t, std::int64_t> gx,
                              std::pair<std::int64_t, std::int64_t> gy) {
    const std::int64_t A1 = A * (1000 + gx.first + gx.second) / 1000;
    const std::int64_t D2 = D * dv / 1000 * (1000 + gy.first + gy.second) / 1000;
    return A1 + D2 > 0 ? A1 * 1000 / (A1 + D2) : 500;
}
inline bool decisive_of(U u, std::int64_t A, std::int64_t D, std::int64_t dv, std::int64_t sx, std::int64_t ax,
                        std::int64_t Tx, std::int64_t sy, std::int64_t ay, std::int64_t Ty, bool x_won) {   // 1.4
    if (x_won) return Tx > 0 && !chance_pm(u, win_p(A, D, dv, multiplier(sx, ax, 0), multiplier(sy, ay, Ty)));
    return Ty > 0 && chance_pm(u, win_p(A, D, dv, multiplier(sx, ax, Tx), multiplier(sy, ay, 0)));
}
struct Cand {
    std::int64_t order = 0, strength = 0;
};
inline std::int64_t fought_pick(const std::vector<Cand>& cand) {   // 2
    Cand best = cand.front();
    for (const Cand& c : cand) {
        if (c.strength > best.strength || (c.strength == best.strength && c.order < best.order)) best = c;
    }
    return best.order;
}
inline std::int64_t war_value(std::int64_t charge, std::int64_t record, const std::string& cause_key,
                              std::int64_t winner, std::int64_t loser, std::int64_t c) {   // 3.1
    if (charge != 1 || record == 1) return 0;
    if (cause_key == "peace" || cause_key == "war_won") return winner == c ? 1 : (loser == c ? 2 : 0);
    if (cause_key == "truce") return 3;
    return 0;
}
inline std::int64_t ruin_value(std::int64_t how, std::int64_t ending) { return how == 0 ? ending : 0; }   // 3.3
inline std::int64_t vacancy_of(const std::string& k) {   // 3.7
    if (k == "figure_died") return 0;
    if (k == "exiled") return 2;
    if (k == "order_founded") return 3;
    return 1;
}
struct Town {
    std::int64_t u = 0, pop = 0;
    bool exposed = false;
};
inline std::int64_t new_seat_choice(std::int64_t cap_free, bool cap_exposed, const std::vector<Town>& towns) {   // 3.4
    if (cap_free != 0 && !cap_exposed) return cap_free;
    fa04_f::Towns ne, all;
    for (const Town& t : towns) {
        all.emplace_back(t.u, t.pop);
        if (!t.exposed) ne.emplace_back(t.u, t.pop);
    }
    if (!ne.empty()) return fa04_f::most_populous(ne);
    return fa04_f::realm_seat_place(cap_free, all);
}
inline bool exposed_of(std::int64_t region, const std::vector<std::int64_t>& nbs,
                       const std::map<std::int64_t, std::int64_t>& owner, const std::set<std::int64_t>& enemies) {
    std::vector<std::int64_t> rs = {region};
    rs.insert(rs.end(), nbs.begin(), nbs.end());
    for (const std::int64_t r : rs) {
        const auto it = owner.find(r);
        if (enemies.count(it == owner.end() ? 0 : it->second) != 0U) return true;
    }
    return false;
}
inline bool emblem_ok(std::int64_t t, const std::string& em, const std::set<std::string>& used) {   // 3.6
    return t >= 16 || used.count(em) == 0U;
}
struct PinEv {
    std::int64_t id = 0;
    std::string key;
    std::int64_t outcome = -1;   // -1: None
};
inline std::vector<std::int64_t> summary_pins_041(std::vector<PinEv> evs) {   // 3.2
    std::sort(evs.begin(), evs.end(), [](const PinEv& a, const PinEv& b) { return a.id < b.id; });
    std::vector<std::int64_t> out;
    for (const char* want : {"order_bereft", "order_founded", "order_seat_lost"}) {
        for (const PinEv& e : evs) {
            if (out.size() >= 12U) return out;
            if (e.key == want && (e.key != "order_seat_lost" || e.outcome == 1)) out.push_back(e.id);
        }
    }
    return out;
}
// 3.6 without the name filter: (name, emblem, attempt index or "fallback").
struct Named {
    std::string name, emblem, how;
};
inline Named name_attempts_041(const std::vector<std::string>& forms, const std::vector<std::string>& ems,
                               const std::string& place, const std::string& god, const std::set<std::string>& used,
                               const std::set<std::string>& reg, std::int64_t o) {
    const auto pick = [&](std::int64_t tt, std::int64_t k, std::size_t n) {
        return static_cast<std::size_t>(fa04_f::D(fa04_f::VEC_SEED, "hist.orders.name", 4000, o, tt, k) % n);
    };
    for (std::int64_t tt = 0; tt < 16; ++tt) {
        const std::string& form = forms[pick(tt, 0, forms.size())];
        const std::string& em = ems[pick(tt, 1, ems.size())];
        const std::string nm = fa04_f::fill(form, em, place, god);
        if (emblem_ok(tt, em, used) && reg.count(nm) == 0U && !fa04_f::repeats_word(nm)) return {nm, em, d(tt)};
    }
    std::vector<std::pair<std::string, std::string>> att;
    for (std::int64_t tt = 16; tt < 32; ++tt) {
        const std::string& form = forms[pick(tt, 0, forms.size())];
        const std::string& em = ems[pick(tt, 1, ems.size())];
        const std::string nm = fa04_f::fill(form, em, place, god);
        att.emplace_back(nm, em);
        if (reg.count(nm) == 0U && !fa04_f::repeats_word(nm)) break;
    }
    const auto [nm, em] = fa04_f::pick_plain(att, place, reg);
    return {nm, em, "fallback"};
}
inline std::vector<std::string> tuning_messages_041(const std::map<std::string, std::int64_t>& t) {   // 7.1's bounds
    std::vector<std::string> out;
    for (const fa04aapi::BattleField& f : fa04aapi::battle_fields()) {
        const auto it = t.find(f.name);
        if (it != t.end() && (it->second < f.lo || it->second > f.hi)) {
            out.push_back("history.orders " + f.name + " " + d(it->second) + " is outside " + d(f.lo) + " to " + d(f.hi));
        }
    }
    return out;
}

// The formula vectors (the reference's `vectors_041()`), line for line.
inline std::map<std::string, std::vector<std::string>> vectors() {
    std::map<std::string, std::vector<std::string>> v;
    for (const auto& [bp, sp, mp] : std::vector<std::array<std::int64_t, 3>>{
             {80, 70, 50}, {0, 0, 0}, {0, 70, 0}, {500, 500, 500}, {1, 0, 0}}) {
        const BT t{bp, sp, mp, 200};
        for (const bool at : {false, true}) {
            for (const bool ms : {false, true}) {
                v["strength"].push_back(d(bp) + " " + d(sp) + " " + d(mp) + " " + tf(at) + " " + tf(ms) + " -> " +
                                        d(order_strength(t, at, ms)));
            }
        }
    }
    for (const std::int64_t mx : {0, 1, 200, 1000}) {
        for (const auto& ss : std::vector<std::vector<std::int64_t>>{{}, {80}, {200}, {200, 150}, {500, 500, 500}}) {
            v["side_term"].push_back(d(mx) + " [" + j(ss) + "] -> " + d(side_term(mx, ss)));
        }
    }
    const std::int64_t big = std::int64_t{1} << 39;
    for (const auto& [A, D, dv] : std::vector<std::array<std::int64_t, 3>>{{1000, 1000, 1000},
                                                                           {1000, 1000, 1300},
                                                                           {0, 0, 1000},
                                                                           {1, 0, 1000},
                                                                           {0, 5, 1000},
                                                                           {987654, 123457, 1150},
                                                                           {big, big - 7, 1500}}) {
        for (const auto& [sx, ax, sy, ay] : std::vector<std::array<std::int64_t, 4>>{
                 {0, 0, 0, 0}, {600, 0, 0, 0}, {900, 150, 700, 0}, {0, 0, 800, 200}}) {
            for (const auto& [Tx, Ty] : std::vector<std::pair<std::int64_t, std::int64_t>>{
                     {0, 0}, {200, 0}, {0, 200}, {200, 120}, {1000, 1000}}) {
                const std::int64_t p = win_p(A, D, dv, multiplier(sx, ax, Tx), multiplier(sy, ay, Ty));
                v["win_p"].push_back(d(A) + " " + d(D) + " " + d(dv) + " " + d(sx) + " " + d(ax) + " " + d(Tx) + " " +
                                     d(sy) + " " + d(ay) + " " + d(Ty) + " -> " + d(p));
            }
        }
    }
    for (const auto& [A, D, dv] : std::vector<std::array<std::int64_t, 3>>{
             {1000, 1000, 1000}, {987654, 123457, 1150}, {0, 0, 1000}, {17, 3, 1400}}) {
        v["built"].push_back("unled " + d(A) + " " + d(D) + " " + d(dv) + " -> " + d(built_unled(A, D, dv)) + " " +
                             d(win_p(A, D, dv, 1000, 1000)));
        for (const auto& [gx, gy] : std::vector<std::pair<std::pair<std::int64_t, std::int64_t>,
                                                          std::pair<std::int64_t, std::int64_t>>>{
                 {{600, 0}, {0, 0}}, {{900, 150}, {700, 0}}, {{0, 0}, {800, 200}}}) {
            v["built"].push_back("led " + d(A) + " " + d(D) + " " + d(dv) + " " + d(gx.first) + " " + d(gx.second) +
                                 " " + d(gy.first) + " " + d(gy.second) + " -> " + d(built_led(A, D, dv, gx, gy)) + " " +
                                 d(win_p(A, D, dv, multiplier(gx.first, gx.second, 0), multiplier(gy.first, gy.second, 0))));
        }
    }
    for (const auto& [A, D, dv, sx, sy, Tx, Ty] : std::vector<std::array<std::int64_t, 7>>{
             {1000, 1000, 1000, 0, 0, 200, 0},
             {1000, 1000, 1000, 0, 0, 0, 200},
             {1000, 1000, 1000, 0, 0, 200, 150},
             {5000, 1000, 1200, 700, 0, 120, 0},
             {1000, 1000, 1000, 0, 0, 0, 0}}) {
        const std::int64_t p = win_p(A, D, dv, multiplier(sx, 0, Tx), multiplier(sy, 0, Ty));
        const std::int64_t px = win_p(A, D, dv, multiplier(sx, 0, 0), multiplier(sy, 0, Ty));
        const std::int64_t py = win_p(A, D, dv, multiplier(sx, 0, Tx), multiplier(sy, 0, 0));
        std::set<U> us;
        for (const std::int64_t q : {p, px, py}) {
            const std::int64_t qq = std::min<std::int64_t>(q * ONE / 1000, ONE - 1);
            us.insert(static_cast<U>(qq) << 32U);
            us.insert(static_cast<U>(std::max<std::int64_t>(qq - 1, 0)) << 32U);
        }
        for (const U u : us) {
            const bool xw = chance_pm(u, p);
            v["decisive"].push_back(d(A) + " " + d(D) + " " + d(dv) + " " + d(sx) + " " + d(sy) + " " + d(Tx) + " " +
                                    d(Ty) + " u=" + std::to_string(u) + " -> p " + d(p) + " won " + (xw ? "x" : "y") +
                                    " decisive " + tf(decisive_of(u, A, D, dv, sx, 0, Tx, sy, 0, Ty, xw)));
        }
    }
    for (const auto& cand : std::vector<std::vector<Cand>>{{{4, 150}, {2, 200}}, {{5, 200}, {3, 200}}, {{9, 80}}}) {
        std::string s;
        for (std::size_t i = 0; i < cand.size(); ++i) s += (i != 0U ? " " : "") + d(cand[i].order) + ":" + d(cand[i].strength);
        v["fought_pick"].push_back(s + " -> " + d(fought_pick(cand)));
    }
    for (const std::int64_t ch : {1, 2}) {
        for (const std::int64_t rec : {0, 1}) {
            for (const char* k : {"peace", "war_won", "truce", "battle", "civ_founded", ""}) {
                for (const auto& [wn, ls, c] : std::vector<std::array<std::int64_t, 3>>{{3, 5, 3}, {3, 5, 5}, {3, 5, 7}}) {
                    v["war"].push_back(d(ch) + " " + d(rec) + " " + k + " " + d(wn) + " " + d(ls) + " " + d(c) + " -> " +
                                       d(war_value(ch, rec, k, wn, ls, c)));
                }
            }
        }
    }
    for (const std::int64_t h : {0, 1, 2}) {
        for (std::int64_t en = 0; en < 7; ++en) v["ruin"].push_back(d(h) + " " + d(en) + " -> " + d(ruin_value(h, en)));
    }
    for (const char* k : {"figure_died", "fell_in_battle", "hero_slain", "exiled", "order_founded", "bearer_corrupted",
                          "civ_conquered"}) {
        v["vacancy"].push_back(std::string(k) + " -> " + d(vacancy_of(k)));
    }
    {
        const std::vector<Town> towns = {{11, 300, false}, {12, 900, true}, {13, 900, false}, {14, 50, false}};
        const std::vector<std::vector<Town>> sets = {towns, {{12, 900, true}, {14, 50, true}}, {{14, 50, false}}, {}};
        for (const auto& [cap, cx] : std::vector<std::pair<std::int64_t, bool>>{{0, false}, {11, false}, {11, true}, {12, true}}) {
            for (const auto& ts : sets) {
                std::string s;
                for (std::size_t i = 0; i < ts.size(); ++i) {
                    s += (i != 0U ? " " : "") + d(ts[i].u) + ":" + d(ts[i].pop) + ":" + tf(ts[i].exposed);
                }
                v["seat_choice"].push_back(d(cap) + " " + tf(cx) + " [" + s + "] -> " + d(new_seat_choice(cap, cx, ts)));
            }
        }
    }
    {
        struct EC {
            std::int64_t reg;
            std::vector<std::int64_t> nbs;
            std::map<std::int64_t, std::int64_t> owner;
            std::set<std::int64_t> enemies;
        };
        const std::vector<EC> cases = {{1, {2, 3}, {{1, 7}, {2, 7}, {3, 7}}, {9}},
                                       {1, {2, 3}, {{1, 7}, {2, 9}, {3, 7}}, {9}},
                                       {1, {2, 3}, {{1, 9}}, {9}},
                                       {1, {}, {{1, 7}}, {}},
                                       {4, {5}, {{4, 7}, {5, 8}}, {8, 9}}};
        for (const EC& c : cases) {
            std::string ow;
            for (const auto& [r, o] : c.owner) ow += (ow.empty() ? "" : " ") + d(r) + ":" + d(o);
            v["exposed"].push_back(d(c.reg) + " [" + j(c.nbs) + "] " + ow + " [" +
                                   j(std::vector<std::int64_t>(c.enemies.begin(), c.enemies.end())) + "] -> " +
                                   tf(exposed_of(c.reg, c.nbs, c.owner, c.enemies)));
        }
    }
    for (const std::int64_t tt : {0, 15, 16, 31}) {
        for (const char* em : {"Grey Tower", "Long Wall"}) {
            v["emblem_ok"].push_back(d(tt) + " " + em + " -> " + tf(emblem_ok(tt, em, {"Grey Tower", "Iron Gate"})));
        }
    }
    {
        std::set<std::string> reg = {"The Order of the Grey Tower"};
        std::set<std::string> used;
        const auto& ems = fa04api::emblems();
        const std::vector<std::string> one = {"The {emblem}"};
        const std::vector<std::string> two = {"Grey Tower", "Iron Gate"};
        struct NC {
            std::int64_t o;
            std::vector<std::string> forms, ems;
            std::string place, god;
        };
        const std::vector<NC> cases = {{3, fa04api::default_forms(), ems.at("border"), "Harl", ""},
                                       {4, fa04api::default_forms(), ems.at("border"), "Esk", ""},
                                       {5, one, two, "Harl", ""},
                                       {6, one, two, "Harl", ""},
                                       {7, one, two, "Harl", ""},
                                       {8, fa04api::default_holy_forms(), ems.at("holy"), "Esk", "Aumar"}};
        for (const NC& c : cases) {
            const Named n = name_attempts_041(c.forms, c.ems, c.place, c.god, used, reg, c.o);
            reg.insert(n.name);
            used.insert(n.emblem);
            v["names_041"].push_back(d(c.o) + " " + c.place + " -> " + n.name + " | " + n.emblem + " | " + n.how);
        }
    }
    {
        const auto pins = [&](const std::vector<PinEv>& evs) { v["pins_041"].push_back(j(summary_pins_041(evs))); };
        pins({{1, "order_founded", -1}, {2, "order_bereft", -1}});
        std::vector<PinEv> f15;
        for (std::int64_t i = 1; i < 16; ++i) f15.push_back({i, "order_founded", -1});
        pins(f15);
        pins({{9, "order_seat_lost", 1}, {3, "order_bereft", -1}, {5, "order_founded", -1}, {7, "order_seat_lost", 0}});
        std::vector<PinEv> mix;
        for (std::int64_t i = 20; i < 25; ++i) mix.push_back({i, "order_bereft", -1});
        for (std::int64_t i = 1; i < 9; ++i) mix.push_back({i, "order_founded", -1});
        mix.push_back({30, "order_seat_lost", 1});
        pins(mix);
    }
    {
        const std::map<std::string, std::int64_t> base = {{"battle_permille", 108}, {"seat_battle_permille", 95},
                                                          {"master_battle_permille", 67}, {"side_battle_max", 270}};
        const auto line = [&](const std::string& key, std::int64_t val) {
            std::map<std::string, std::int64_t> t = base;
            if (!key.empty()) t[key] = val;
            std::string ms;
            const auto m = tuning_messages_041(t);
            for (std::size_t i = 0; i < m.size(); ++i) ms += (i != 0U ? " | " : "") + m[i];
            v["tuning_041"].push_back(fa04_f::py_list(key.empty() ? std::vector<std::string>{}
                                                                  : std::vector<std::string>{key}) + " -> " + ms);
        };
        line("", 0);
        line("battle_permille", 501);
        line("seat_battle_permille", -1);
        line("master_battle_permille", 500);
        line("side_battle_max", 1001);
        line("side_battle_max", 0);
    }
    return v;
}

}  // namespace fa04a_f

namespace fa04a_check {

using fa03_f::d;
using fa04_check::World;
using p508_check::I;
using p508_check::Row;

inline bool is_battle(const std::string& k) { return fa04_check::is_battle(k); }
inline std::vector<std::int64_t> battles(const World& w) {
    std::vector<std::int64_t> out;
    for (const char* k : {"battle", "battle_at_pass", "allied_battle", "battle_led"}) {
        for (const std::int64_t e : w.of(k)) out.push_back(e);
    }
    std::sort(out.begin(), out.end());
    return out;
}
inline std::int64_t first_cause(const World& w, std::int64_t e) {
    const auto cs = w.causes(e);
    return cs.empty() ? 0 : cs.front();
}
inline bool near(const World& w, std::int64_t a, std::int64_t b) {
    if (a == b) return true;
    for (const Row& r : w.x.w.rows("region_border")) {
        if ((I(r, 0) == a && I(r, 1) == b) || (I(r, 0) == b && I(r, 1) == a)) return true;
    }
    return false;
}
// 3.7: the order's master before the 140 e.
inline std::int64_t previous_master(const World& w, std::int64_t o, std::int64_t e) {
    std::int64_t last = 0;
    for (const std::int64_t q : w.of("order_master")) {
        if (q < e && w.one(q, "order") == o) last = q;
    }
    if (last != 0) return w.one(last, "figure");
    const auto it = w.orders.find(o);
    return it == w.orders.end() ? 0 : w.one(I(*it->second, 8), "founder");
}
inline bool o7_ok(const World& w, std::int64_t e) {
    const std::int64_t x = first_cause(w, e);
    return w.v(e, "war") == fa04a_f::war_value(w.v(e, "charge"), w.v(e, "record"), x != 0 ? w.key(x) : "",
                                               x != 0 ? w.one(x, "winner") : 0, x != 0 ? w.one(x, "loser") : 0,
                                               w.one(e, "civilization"));
}
inline bool o8_ok(const World& w, std::int64_t e, std::set<std::pair<std::int64_t, std::int64_t>>& seen_side) {
    const std::int64_t b = first_cause(w, e);
    const std::int64_t dec = w.v(e, "decisive"), at = w.v(e, "at_seat");
    const std::pair<std::int64_t, std::int64_t> key{b, w.one(e, "civilization")};
    const bool ok = (dec == 1 || at == 1) && (dec == 0 || w.v(e, "won") == 1) && seen_side.count(key) == 0U;
    seen_side.insert(key);
    return ok;
}
inline bool o9_ok(const World& w, std::int64_t e) {
    const std::int64_t fo = w.one(e, "former");
    const std::int64_t u = w.seats.count(fo) != 0U ? I(*w.seats.at(fo), 6) : 0;
    std::int64_t want = 0;
    if (w.v(e, "how") == 0 && u != 0 && w.x.w.stl.count(u) != 0U) want = I(*w.x.w.stl.at(u), 14);
    return w.v(e, "ruin") == want;
}
inline bool o11_ok(const World& w, std::int64_t e) {
    const auto cs = w.causes(e);
    const std::int64_t x = cs.size() == 1U ? cs.front() : 0;
    return w.one(e, "former") == previous_master(w, w.one(e, "order"), e) && x != 0 &&
           w.v(e, "vacancy") == fa04a_f::vacancy_of(w.key(x));
}
// 6 item 2's first sentence for battle b and its cause x of kind 136 or 139.
inline bool order_cause_fits(const World& w, std::int64_t b, std::int64_t x) {
    const std::int64_t o = w.one(x, "order");
    const auto it = w.orders.find(o);
    if (it == w.orders.end() || I(*it->second, 8) >= b) return false;
    const std::int64_t win = w.one(b, "winner");
    bool serving = false;
    for (const Row* q : w.order_rows("serves", o)) {
        if (I(*q, 3) == win && I(*q, 7) == x && fa04_check::in_force_event(*q, b)) serving = true;
    }
    if (!serving) return false;
    const std::int64_t r = w.x.w.ev.at(b).region;
    for (const auto& [sid, s] : w.seats) {
        if (w.seat_order(sid) != o || I(*s, 10) >= b || (I(*s, 12) != 0 && I(*s, 12) < b)) continue;
        if (near(w, r, I(*s, 3))) return true;
    }
    return false;
}
inline std::vector<std::string> o14_problems(const World& w) {
    std::vector<std::string> out;
    for (const std::int64_t b : battles(w)) {
        for (const std::int64_t x : w.causes(b)) {
            const std::string k = w.key(x);
            if ((k == "order_founded" || k == "order_bereft") && !order_cause_fits(w, b, x)) {
                out.push_back(fa04_check::ev_at(b) + "battle e" + d(b) + " cites order fa" + d(w.one(x, "order")) +
                              " that did not fight beside its winner");
            }
        }
    }
    return out;
}
// 11's added conditions on event rows (one message per failing row, FA-04's message).
inline std::vector<std::string> amended_problems(const World& w) {
    std::vector<std::string> out;
    for (const std::int64_t e : w.of("order_founded")) {
        if (!o7_ok(w, e)) out.push_back(fa04_check::ev_at(e) + "order_founded e" + d(e) + " and its order disagree");
    }
    std::set<std::pair<std::int64_t, std::int64_t>> seen;
    for (const std::int64_t e : w.of("order_fought")) {
        if (!o8_ok(w, e, seen)) out.push_back(fa04_check::ev_at(e) + "order_fought e" + d(e) + " and its battle disagree");
    }
    for (const std::int64_t e : w.of("order_seat_lost")) {
        if (!o9_ok(w, e)) out.push_back(fa04_check::ev_at(e) + "order_seat_lost e" + d(e) + " and its seat disagree");
    }
    for (const std::int64_t e : w.of("order_master")) {
        if (!o11_ok(w, e)) out.push_back(fa04_check::ev_at(e) + "order_master e" + d(e) + " and its figure disagree");
    }
    return out;
}
// 13.2's order of the checks: the section of a message, and the row for event sections.
inline std::pair<int, std::int64_t> rank(const std::string& m) {
    const std::vector<std::string> plain = {"columns do not fit", "state does not fit", "sworn row of",
                                            "serves row of", "order chapter since_event", "order seat si"};
    for (std::size_t i = 0; i < plain.size(); ++i) {
        if (m.find(plain[i]) != std::string::npos) return {static_cast<int>(i), 0};
    }
    const std::vector<std::string> evk = {"order_founded e", "order_fought e", "order_seat_lost e", "order_bereft e",
                                          "order_master e", "order_chapter e"};
    for (std::size_t i = 0; i < evk.size(); ++i) {
        if (m.find(": " + evk[i]) != std::string::npos) {
            const std::size_t a = m.find("row ") + 4;
            return {static_cast<int>(6 + i), std::stoll(m.substr(a, m.find(':', a) - a))};
        }
    }
    if (m.find("cites order fa") != std::string::npos) return {13, 0};
    return {12, 0};
}
// FA-04's O1 to O13 with this stage's amendments merged in 13.2's order, then O14 (the reference's reader_problems at
// 0.41.0): the first element is the first error both readers must give.
inline std::vector<std::string> reader_problems(const World& w, bool first = false) {
    std::vector<std::string> all = fa04_check::reader_problems(w);
    for (const std::string& m : amended_problems(w)) {
        if (std::find(all.begin(), all.end(), m) == all.end()) all.push_back(m);
    }
    for (const std::string& m : o14_problems(w)) all.push_back(m);
    std::stable_sort(all.begin(), all.end(), [](const std::string& a, const std::string& b) { return rank(a) < rank(b); });
    if (first && all.size() > 1U) all.resize(1);
    return all;
}
// 6 items 3, 4, 5 and 10 on rows (the reference's violations_041 and its messages).
inline std::vector<std::string> violations(const World& w, const fa04aapi::BattleTuning& t) {
    std::vector<std::string> out;
    for (const std::int64_t e : w.of("order_fought")) {
        const std::int64_t o = w.one(e, "order");
        const std::int64_t b = first_cause(w, e);
        if (w.v(e, "decisive") == 1) {
            bool cites = false;
            for (const std::int64_t x : w.causes(b)) {
                const std::string k = w.key(x);
                if ((k == "order_founded" || k == "order_bereft") && w.one(x, "order") == o) cites = true;
            }
            if (w.v(e, "won") != 1 || !cites) out.push_back("3: decisive e" + d(e) + " does not cite a battle that cites fa" + d(o));
        }
        const std::int64_t s = w.v(e, "strength");
        if (s > t.battle + t.seat + t.master || (w.v(e, "at_seat") == 1 && s < t.battle + t.seat)) {
            out.push_back("5: e" + d(e) + " strength " + d(s) + " outside its bounds");
        }
        if (s <= 0) out.push_back("5: e" + d(e) + " strength " + d(s));
    }
    std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t> seen;
    for (const std::int64_t e : w.of("order_fought")) {
        const std::int64_t b = first_cause(w, e);
        std::int64_t war = 0;
        for (const std::int64_t x : w.causes(b)) {
            if (w.key(x) == "war_declared" && (war == 0 || x < war)) war = x;
        }
        const std::pair<std::int64_t, std::int64_t> k{w.one(e, "order"), war};
        if (seen.count(k) != 0U) {
            out.push_back("4: e" + d(seen.at(k)) + " and e" + d(e) + " of fa" + d(k.first) + " in war e" + d(k.second));
        }
        seen[k] = e;
    }
    if (static_cast<std::int64_t>(w.order_events().size()) > fa04aapi::ORDER_EVENTS_MAX) {
        out.push_back("10: " + d(static_cast<std::int64_t>(w.order_events().size())) + " order events");
    }
    return out;
}
// 8 item 5: the four stats after order_summary_pinned.
inline std::vector<std::pair<std::string, std::string>> stats_041(const World& w) {
    std::int64_t at = 0, dec = 0, cit = 0;
    for (const std::int64_t e : w.of("order_fought")) {
        at += w.v(e, "at_seat") == 1 ? 1 : 0;
        dec += w.v(e, "decisive") == 1 ? 1 : 0;
    }
    for (const std::int64_t b : battles(w)) {
        for (const std::int64_t x : w.causes(b)) {
            const std::string k = w.key(x);
            if (k == "order_founded" || k == "order_bereft") {
                ++cit;
                break;
            }
        }
    }
    std::string ruin;
    for (std::int64_t r = 1; r <= 6; ++r) {
        std::int64_t n = 0;
        for (const std::int64_t e : w.of("order_seat_lost")) n += w.v(e, "ruin") == r ? 1 : 0;
        ruin += (r == 1 ? "" : "/") + d(n);
    }
    return {{"orders_fought_at_seat", d(at)}, {"orders_fought_decisive", d(dec)}, {"battles_citing_orders", d(cit)},
            {"order_seats_lost_by_ruin", ruin}};
}
// 3.2 on rows.
inline std::vector<std::int64_t> summary_pins(const World& w) {
    std::vector<fa04a_f::PinEv> evs;
    for (const char* k : {"order_bereft", "order_founded", "order_seat_lost"}) {
        for (const std::int64_t e : w.of(k)) {
            evs.push_back({e, k, std::string(k) == "order_seat_lost" ? w.v(e, "outcome") : -1});
        }
    }
    return fa04a_f::summary_pins_041(evs);
}
// 8 item 2: `; fought <n>[, decisive <d>]` when n > 0.
inline std::string fought_part(const World& w, std::int64_t o) {
    std::int64_t n = 0, dn = 0;
    for (const std::int64_t e : w.of("order_fought")) {
        if (w.one(e, "order") != o) continue;
        ++n;
        dn += w.v(e, "decisive") == 1 ? 1 : 0;
    }
    if (n == 0) return "";
    return "; fought " + d(n) + (dn != 0 ? ", decisive " + d(dn) : std::string());
}

}  // namespace fa04a_check
