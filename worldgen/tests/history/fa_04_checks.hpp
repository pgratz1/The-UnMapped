#pragma once

// FA-04 (docs/specs/fa-04-knightly-orders.md r2, with the hunt charge 6): the C++ port of the test writer's reference
// (worldgen/tests/reference/fa_04_orders_reference.py):
//   - fa04_f: the formula vectors of golden/fa-04-orders.txt (windows, the great war, the quiet chance, chance_pm, the
//     fate of 6.1, the host of 6.3, the seat places of 5.1 and 5.2, the col cell, the tellings, the keyed draws of
//     streams 153 to 158, the names of 4.6 without the name filter, the data checks of 11.3 and 11.4, the pins of 12.2,
//     the hunt founder of 2.2 "Charge 6"),
//     each line exactly as the reference prints it;
//   - fa04_check: on a world's rows, the reader checks O1 to O13 of 13.2 (the reference's messages, in its order), the
//     invariants of 16 that rows show (item 16, the hunt, from r2), the draw-level checks of streams 153, 156, 157 and 158, and the stats of 14.1
//     item 7.

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "fa_03_checks.hpp"
#include "fa_04_api.hpp"

namespace fa04_f {

using U = std::uint64_t;
using fa03_f::d;
inline constexpr std::int64_t ONE = std::int64_t{1} << 32;
inline constexpr std::uint64_t VEC_SEED = 42;
inline constexpr std::int64_t NONE_L = -1;   // a tick step

inline std::string du(U x) { return std::to_string(x); }
inline std::string j(const std::vector<std::int64_t>& xs) {
    std::string s;
    for (std::size_t i = 0; i < xs.size(); ++i) s += (i != 0U ? " " : "") + d(xs[i]);
    return s;
}
inline U D(std::uint64_t seed, const std::string& stream, std::int64_t year, std::int64_t a, std::int64_t b,
           std::int64_t k) {
    return fa03_f::D(seed, stream, year, a, b, k);
}
inline bool chance_pm(U u, std::int64_t p) {
    return static_cast<std::int64_t>(u >> 32U) < std::min<std::int64_t>(ONE, p * ONE / 1000);
}
inline std::int64_t quiet_p(std::int64_t p, std::int64_t L) { return L == NONE_L ? p : std::min<std::int64_t>(1000, p * L); }
inline std::pair<std::int64_t, std::int64_t> windows(std::int64_t E, std::int64_t o, std::int64_t c) {
    return {E * o / 1000, E * c / 1000};
}
inline bool great_war(std::int64_t won, std::int64_t years, std::int64_t gwb, std::int64_t gwy) {
    return won >= gwb || years >= gwy;
}
struct Fate {
    std::int64_t watch = 0, exile = 0, end = 0;
};
inline std::int64_t fate_weights(bool watch_ok, std::int64_t host, const Fate& f) {
    return (watch_ok ? f.watch : 0) + (host != 0 ? f.exile : 0) + f.end;
}
// 6.1: (outcome, drawn).
inline std::pair<std::int64_t, bool> fate_outcome(bool watch_ok, std::int64_t host, const Fate& f, U u) {
    const std::int64_t W = fate_weights(watch_ok, host, f);
    if (W == f.end) return {2, false};
    const std::int64_t x = static_cast<std::int64_t>(u % static_cast<U>(W));
    if (watch_ok && x < f.watch) return {0, true};
    if (host != 0 && x < (watch_ok ? f.watch : 0) + f.exile) return {1, true};
    return {2, true};
}
using Towns = std::vector<std::pair<std::int64_t, std::int64_t>>;   // (settlement, population)
inline std::int64_t most_populous(const Towns& ts) {
    if (ts.empty()) return 0;
    return std::min_element(ts.begin(), ts.end(), [](const auto& a, const auto& b) {
               return std::make_pair(-a.second, a.first) < std::make_pair(-b.second, b.first);
           })->first;
}
inline std::int64_t realm_seat_place(std::int64_t cap_free, const Towns& free_towns) {
    return cap_free != 0 ? cap_free : most_populous(free_towns);
}
inline std::int64_t border_place(std::vector<std::int64_t> regions, const std::map<std::int64_t, bool>& owner,
                                 const std::map<std::int64_t, Towns>& free_in, std::int64_t cap_free,
                                 const Towns& free_towns) {
    std::sort(regions.begin(), regions.end());
    for (const std::int64_t r : regions) {
        const auto o = owner.find(r);
        const auto f = free_in.find(r);
        if (o != owner.end() && o->second && f != free_in.end() && !f->second.empty()) return most_populous(f->second);
    }
    return realm_seat_place(cap_free, free_towns);
}
inline std::int64_t host_of(const std::array<std::vector<std::int64_t>, 3>& classes,
                            const std::map<std::int64_t, std::int64_t>& pop) {
    for (const auto& cl : classes) {
        if (cl.empty()) continue;
        return *std::min_element(cl.begin(), cl.end(), [&](std::int64_t a, std::int64_t b) {
            return std::make_pair(-pop.at(a), a) < std::make_pair(-pop.at(b), b);
        });
    }
    return 0;
}
inline std::int64_t chebyshev(std::pair<std::int64_t, std::int64_t> a, std::pair<std::int64_t, std::int64_t> b) {
    return std::max(std::abs(a.first - b.first), std::abs(a.second - b.second));
}
inline bool col_ok(std::pair<std::int64_t, std::int64_t> cell, std::int64_t region_of_cell, std::int64_t r, bool taken,
                   const std::vector<std::pair<std::int64_t, std::int64_t>>& seats, std::int64_t spacing) {
    if (region_of_cell != r || taken) return false;
    return std::all_of(seats.begin(), seats.end(), [&](const auto& s) { return chebyshev(cell, s) > spacing; });
}
inline std::int64_t telling_founded(std::int64_t o) { return o % 3; }
inline std::int64_t telling_pair(std::int64_t o, std::int64_t x) { return (o + x) % 3; }

// 4.6 without the name filter (the vectors): FA-03a's word test, joiner and numerals.
inline std::string replace_all(std::string s, const std::string& a, const std::string& b) {
    for (std::size_t p = s.find(a); p != std::string::npos; p = s.find(a, p + b.size())) s.replace(p, a.size(), b);
    return s;
}
inline std::string fill(const std::string& form, const std::string& emblem, const std::string& place,
                        const std::string& god) {
    return replace_all(replace_all(replace_all(form, "{emblem}", emblem), "{place}", place), "{god}", god);
}
inline std::vector<std::string> words(const std::string& name) {
    std::vector<std::string> out;
    std::string cur;
    auto flush = [&] {
        out.push_back(cur);
        cur.clear();
    };
    for (const char ch : name) {
        if (ch == ' ') {
            flush();
            continue;
        }
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')) {
            cur += static_cast<char>(ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch);
        }
    }
    flush();
    return out;
}
inline bool repeats_word(const std::string& name) {
    std::set<std::string> seen;
    for (const std::string& w : words(name)) {
        if (w.size() < 4U) continue;
        if (!seen.insert(w).second) return true;
    }
    return false;
}
inline bool has_of_word(const std::string& name) {
    for (const std::string& w : words(name)) {
        if (w == "of") return true;
    }
    return false;
}
inline std::string roman(std::int64_t k) {
    static const std::vector<std::pair<std::int64_t, const char*>> table = {
        {1000, "M"}, {900, "CM"}, {500, "D"}, {400, "CD"}, {100, "C"}, {90, "XC"}, {50, "L"},
        {40, "XL"},  {10, "X"},   {9, "IX"},  {5, "V"},    {4, "IV"},  {1, "I"}};
    std::string s;
    for (const auto& [v, r] : table) {
        while (k >= v) {
            s += r;
            k -= v;
        }
    }
    return s;
}
inline std::pair<std::string, std::string> pick_plain(const std::vector<std::pair<std::string, std::string>>& att,
                                                      const std::string& place, const std::set<std::string>& reg) {
    auto ok = [&](const std::string& n) { return reg.count(n) == 0U && !repeats_word(n); };
    for (const auto& [n, em] : att) {
        if (ok(n)) return {n, em};
    }
    std::vector<std::pair<std::string, std::string>> ofs;
    for (const auto& [n, em] : att) ofs.emplace_back(n + (has_of_word(n) ? " at " : " of ") + place, em);
    for (const auto& [n, em] : ofs) {
        if (ok(n)) return {n, em};
    }
    std::pair<std::string, std::string> base = ofs.front();
    for (const auto& x : ofs) {
        if (!repeats_word(x.first)) {
            base = x;
            break;
        }
    }
    for (std::int64_t k = 2; k <= 100; ++k) {
        const std::string n = base.first + " " + roman(k);
        if (reg.count(n) == 0U) return {n, base.second};
    }
    return {"", ""};
}

// 11.3's data checks on a tuning (the reference's tuning_messages, its order and messages).
struct OT {
    std::map<std::string, std::int64_t> i;
    std::map<std::string, std::map<std::string, std::int64_t>> rec;   // found_permille, fate
    std::map<std::string, std::vector<std::string>> founders;
    std::vector<std::string> default_forms, default_holy_forms, default_seat_forms;
};
inline OT shipped_ot() {
    OT t;
    for (const auto& f : fa04api::int_fields()) t.i[f.name] = f.shipped;
    for (const auto& [k, v] : fa04api::found_permille_shipped()) t.rec["found_permille"][k] = v;
    for (std::size_t x = 0; x < 3U; ++x) t.rec["fate"][fa04api::fate_keys()[x]] = fa04api::fate_shipped()[x];
    t.founders = fa04api::founders_shipped();
    t.default_forms = fa04api::default_forms();
    t.default_holy_forms = fa04api::default_holy_forms();
    t.default_seat_forms = fa04api::default_seat_forms();
    return t;
}
inline std::vector<std::string> tuning_messages(const OT& t) {
    std::vector<std::string> out;
    const auto bound = [&](const std::string& name) {
        for (const auto& f : fa04api::int_fields()) {
            if (f.name != name) continue;
            const std::int64_t v = t.i.at(name);
            if (v < f.lo || v > f.hi) {
                out.push_back("history.orders " + name + " " + d(v) + " is outside " + d(f.lo) + " to " + d(f.hi));
            }
        }
    };
    const auto rec = [&](const std::string& name, const std::vector<std::string>& keys, std::int64_t lo, std::int64_t hi) {
        const auto& r = t.rec.at(name);
        for (const std::string& k : keys) {
            const auto it = r.find(k);
            if (it == r.end()) {
                out.push_back("history.orders " + name + " lacks " + k);
            } else if (it->second < lo || it->second > hi) {
                out.push_back("history.orders " + name + "." + k + " " + d(it->second) + " is outside " + d(lo) +
                              " to " + d(hi));
            }
        }
    };
    const auto list = [&](const std::string& name, const std::vector<std::string>& v) {
        if (v.empty() || v.size() > 9U) out.push_back("history.orders " + name + " holds " + d(static_cast<std::int64_t>(v.size())) + " strings");
    };
    for (const char* n : {"enabled", "open_permille", "close_permille", "great_war_battles", "great_war_years"}) bound(n);
    rec("found_permille", fa04api::charges(), 0, 1000);
    for (const std::string& c : fa04api::charges()) {
        const auto it = t.founders.find(c);
        const std::size_t n = it == t.founders.end() ? 0U : it->second.size();
        if (n < 1U || n > 3U) out.push_back("history.orders founders " + c + " holds " + d(static_cast<std::int64_t>(n)) + " words");
    }
    for (const char* n : {"realm_orders_max", "world_orders_max", "seat_spacing"}) bound(n);
    rec("fate", fa04api::fate_keys(), 0, 1000);
    for (const char* n : {"master_permille", "chapter_permille", "chapter_max"}) bound(n);
    list("default_forms", t.default_forms);
    list("default_holy_forms", t.default_holy_forms);
    list("default_seat_forms", t.default_seat_forms);
    if (t.i.at("open_permille") >= t.i.at("close_permille")) {
        out.push_back("orders open_permille " + d(t.i.at("open_permille")) + " is not below close_permille " +
                      d(t.i.at("close_permille")));
    }
    for (const std::string& c : fa04api::charges()) {
        std::set<std::string> seen;
        const auto it = t.founders.find(c);
        if (it == t.founders.end()) continue;
        for (const std::string& w : it->second) {
            const bool known = (w == "ruler" && c != "hunt") || w == "hero" || w == "champion";   // r2: no ruler for hunt
            if (!known || seen.count(w) != 0U) out.push_back("orders founders " + c + " word " + w + " is unknown");
            seen.insert(w);
        }
    }
    std::vector<std::string> fs = t.default_forms;
    fs.insert(fs.end(), t.default_seat_forms.begin(), t.default_seat_forms.end());
    for (const std::string& f : fs) {
        if (f.find("{emblem}") == std::string::npos) out.push_back("orders default form \"" + f + "\" has no {emblem}");
    }
    for (const std::string& f : t.default_holy_forms) {
        if (f.find("{god}") == std::string::npos) out.push_back("orders default holy form \"" + f + "\" has no {god}");
    }
    if (t.i.at("enabled") == 1 && t.rec.at("fate").at("end") == 0) out.push_back("orders fate end is 0");
    return out;
}

// 2.2 "Charge 6" (r2): the fit of the slayer H as a hunt order's founder (1 the realm's hero, 2 its champion), -1 when
// H founds nothing: the words in list order; H alive, of status 1, uncorrupted and master of no order not ended.
inline std::int64_t hunt_founder(const std::vector<std::string>& words, std::int64_t H, std::int64_t realm_hero,
                                 std::int64_t champion, bool alive, std::int64_t status, bool corrupted, bool master) {
    if (H == 0) return -1;
    for (const std::string& w : words) {
        std::int64_t fit = -1;
        if (w == "hero" && H == realm_hero) {
            fit = 1;
        } else if (w == "champion" && H == champion) {
            fit = 2;
        } else {
            continue;
        }
        if (alive && status == 1 && !corrupted && !master) return fit;
    }
    return -1;
}

// 12.2's pins over (id, key, fit, outcome).
struct PinEv {
    std::int64_t id = 0;
    std::string key;
    std::int64_t fit = -1, outcome = -1;
};
inline std::vector<std::int64_t> summary_pins_of(std::vector<PinEv> evs) {
    std::sort(evs.begin(), evs.end(), [](const PinEv& a, const PinEv& b) { return a.id < b.id; });
    std::vector<std::int64_t> out;
    for (int want = 0; want < 3; ++want) {
        for (const PinEv& e : evs) {
            if (static_cast<std::int64_t>(out.size()) >= fa04api::SUMMARY_ORDER_PINNED) return out;
            if ((want == 0 && e.key == "order_bereft") || (want == 1 && e.key == "order_founded" && (e.fit == 1 || e.fit == 2)) ||
                (want == 2 && e.key == "order_seat_lost" && e.outcome == 1)) {
                out.push_back(e.id);
            }
        }
    }
    return out;
}

inline std::string py_list(const std::vector<std::string>& keys) {   // Python's repr of a sorted list of str
    std::string s = "[";
    for (std::size_t i = 0; i < keys.size(); ++i) s += (i != 0U ? ", '" : "'") + keys[i] + "'";
    return s + "]";
}
inline std::string tf(bool b) { return b ? "1" : "0"; }

// The formula vectors (the reference's `vectors()`), line for line.
inline std::map<std::string, std::vector<std::string>> vectors() {
    std::map<std::string, std::vector<std::string>> v;
    for (const std::int64_t E : {2000, 6000, 12000}) {
        for (const auto& [a, b] : std::vector<std::pair<std::int64_t, std::int64_t>>{{200, 800}, {0, 1000}, {50, 900}, {999, 1000}}) {
            const auto w = windows(E, a, b);
            v["windows"].push_back(d(E) + " " + d(a) + " " + d(b) + " -> " + d(w.first) + " " + d(w.second));
        }
    }
    for (const std::int64_t s : {0, 3, 4, 8}) {
        for (const std::int64_t y : {0, 24, 25, 60}) {
            for (const auto& [gb, gy] : std::vector<std::pair<std::int64_t, std::int64_t>>{{4, 25}, {1, 1}, {8, 60}}) {
                v["great_war"].push_back(d(s) + " " + d(y) + " " + d(gb) + " " + d(gy) + " -> " + tf(great_war(s, y, gb, gy)));
            }
        }
    }
    for (const std::int64_t p : {0, 10, 100, 500, 1000}) {
        for (const std::int64_t L : {NONE_L, std::int64_t{1}, std::int64_t{7}, std::int64_t{100}}) {
            v["quiet_p"].push_back(d(p) + " " + (L == NONE_L ? std::string("None") : d(L)) + " -> " + d(quiet_p(p, L)));
        }
    }
    for (const std::int64_t p : {0, 1, 60, 500, 999, 1000}) {
        const U q = static_cast<U>(std::min<std::int64_t>(p * ONE / 1000, ONE - 1));
        for (const U u : {U{0}, q << 32U, q != 0U ? (q - 1U) << 32U : U{0}, static_cast<U>(ONE - 1) << 32U}) {
            v["chance_pm"].push_back(du(u) + " " + d(p) + " -> " + tf(chance_pm(u, p)));
        }
    }
    const std::vector<Fate> fates = {{400, 400, 200}, {1000, 1000, 1}, {0, 0, 1000}, {0, 500, 1}};
    const std::vector<U> us = {0U, 199U, 399U, 400U, 799U, 800U, 999U, 1000U, 1999U, 2000U, 2000U * 7U + 401U, ~U{0}};
    for (const Fate& fz : fates) {
        for (const bool wok : {false, true}) {
            for (const std::int64_t host : {0, 7}) {
                for (const U u : us) {
                    const auto [oc, dr] = fate_outcome(wok, host, fz, u);
                    v["fate"].push_back(d(fz.watch) + " " + d(fz.exile) + " " + d(fz.end) + " " + tf(wok) + " " + d(host) +
                                        " " + du(u) + " -> " + d(fate_weights(wok, host, fz)) + " " + d(oc) + " " + tf(dr));
                }
            }
        }
    }
    const std::map<std::int64_t, std::int64_t> pops = {{2, 500}, {3, 800}, {4, 800}, {5, 100}, {9, 0}};
    const std::vector<std::array<std::vector<std::int64_t>, 3>> cls = {
        {{{}, {}, {}}}, {{{2}, {3, 4}, {5}}}, {{{}, {3, 4}, {5}}}, {{{}, {}, {9, 5}}}, {{{}, {4, 3}, {}}}, {{{5}, {}, {}}}};
    for (const auto& c : cls) {
        v["host"].push_back(j(c[0]) + " | " + j(c[1]) + " | " + j(c[2]) + " -> " + d(host_of(c, pops)));
    }
    const Towns towns = {{11, 300}, {12, 900}, {13, 900}, {14, 50}};
    for (const std::int64_t cap : {0, 11, 14}) {
        for (const Towns& ft : {towns, Towns{}, Towns{{14, 50}}}) {
            std::string s;
            for (std::size_t i = 0; i < ft.size(); ++i) s += (i != 0U ? " " : "") + d(ft[i].first) + ":" + d(ft[i].second);
            v["places"].push_back("realm " + d(cap) + " [" + s + "] -> " + d(realm_seat_place(cap, ft)));
        }
    }
    struct BorderCase {
        std::vector<std::int64_t> regs;
        std::map<std::int64_t, bool> own;
        std::map<std::int64_t, Towns> fin;
    };
    const std::vector<BorderCase> bcs = {{{1, 2}, {{1, true}, {2, true}}, {{2, {{12, 900}}}, {1, {{11, 300}}}}},
                                         {{1, 2}, {{1, false}, {2, true}}, {{1, {{11, 300}}}, {2, {{14, 50}, {13, 900}}}}},
                                         {{3}, {{3, true}}, {}},
                                         {{}, {}, {}}};
    for (const BorderCase& bc : bcs) {
        for (const std::int64_t cap : {0, 11}) {
            std::vector<std::int64_t> owned;
            for (const auto& [r, o] : bc.own) {
                if (o) owned.push_back(r);
            }
            std::string fins;
            bool first = true;
            for (const auto& [r, ts] : bc.fin) {
                std::vector<std::int64_t> ids;
                for (const auto& t : ts) ids.push_back(t.first);
                fins += (first ? "" : " ") + d(r) + ":" + j(ids);
                first = false;
            }
            v["places"].push_back("border " + j(bc.regs) + " " + j(owned) + " " + fins + " cap " + d(cap) + " -> " +
                                  d(border_place(bc.regs, bc.own, bc.fin, cap, towns)));
        }
    }
    struct ColCase {
        std::pair<std::int64_t, std::int64_t> cell;
        std::int64_t rc, r;
        bool taken;
        std::vector<std::pair<std::int64_t, std::int64_t>> seats;
        std::int64_t sp;
    };
    const std::vector<ColCase> ccs = {{{10, 10}, 3, 3, false, {}, 30},        {{10, 10}, 4, 3, false, {}, 30},
                                      {{10, 10}, 3, 3, true, {}, 30},         {{10, 10}, 3, 3, false, {{40, 10}}, 30},
                                      {{10, 10}, 3, 3, false, {{41, 10}}, 30}, {{10, 10}, 3, 3, false, {{10, 10}}, 0},
                                      {{10, 10}, 3, 3, false, {{11, 11}}, 0}};
    for (const ColCase& c : ccs) {
        std::string s;
        for (std::size_t i = 0; i < c.seats.size(); ++i) s += (i != 0U ? " " : "") + d(c.seats[i].first) + ":" + d(c.seats[i].second);
        v["col"].push_back(d(c.cell.first) + " " + d(c.cell.second) + " " + d(c.rc) + " " + d(c.r) + " " + tf(c.taken) +
                           " [" + s + "] " + d(c.sp) + " -> " + tf(col_ok(c.cell, c.rc, c.r, c.taken, c.seats, c.sp)));
    }
    for (const std::int64_t o : {1, 2, 3, 17, 40}) {
        for (const std::int64_t x : {0, 1, 5, 98}) {
            v["tellings"].push_back(d(o) + " " + d(x) + " -> " + d(telling_founded(o)) + " " + d(telling_pair(o, x)) + " " +
                                    d(telling_pair(o, x)) + " " + d(telling_pair(o, x)));
        }
    }
    for (const std::string& s : fa04api::streams()) {
        for (const auto& [y, a, b, k] : std::vector<std::array<std::int64_t, 4>>{{1200, 1, 2, 3}, {4799, 517, 9, 0}, {0, 0, 0, 0}, {5999, 3, 14, 1}}) {
            v["draws"].push_back(s + " " + d(y) + " " + d(a) + " " + d(b) + " " + d(k) + " -> " + du(D(VEC_SEED, s, y, a, b, k)));
        }
    }
    {
        std::set<std::string> reg = {"The Order of the Grey Tower"};
        const auto& E = fa04api::emblems();
        struct NameCase {
            std::int64_t o;
            std::vector<std::string> forms, ems;
            std::string place, god;
        };
        const std::vector<NameCase> ncs = {
            {3, fa04api::default_forms(), E.at("border"), "Harl", ""},
            {4, fa04api::default_holy_forms(), E.at("holy"), "Esk", "Aumar"},
            {5, fa04api::culture_forms().at("dwarven").order_forms, E.at("pass"), "Durn", ""},
            {6, {"The {emblem}"}, {"Grey Tower"}, "Harl", ""},
            {7, {"The {emblem}"}, {"Grey Tower"}, "Harl", ""},
            {8, {"The {emblem}"}, {"Grey Tower"}, "Harl", ""},
            {9, fa04api::default_holy_forms(), {"Open Hand"}, "Esk", "Aumar"},
            {10, {"The {emblem} of the {emblem}"}, {"Grey Tower"}, "Harl", ""},
            {11, fa04api::default_forms(), E.at("hunt"), "Harl", ""}};   // r2: emblems.hunt
        for (const NameCase& nc : ncs) {
            std::vector<std::pair<std::string, std::string>> att;
            for (std::int64_t t = 0; t < 16; ++t) {
                const std::string& form = nc.forms[D(VEC_SEED, "hist.orders.name", 4000, nc.o, t, 0) % nc.forms.size()];
                const std::string& em = nc.ems[D(VEC_SEED, "hist.orders.name", 4000, nc.o, t, 1) % nc.ems.size()];
                const std::string nm = fill(form, em, nc.place, nc.god);
                att.emplace_back(nm, em);
                if (reg.count(nm) == 0U && !repeats_word(nm)) break;
            }
            const auto [nm, em] = pick_plain(att, nc.place, reg);
            reg.insert(nm);
            v["names"].push_back(d(nc.o) + " " + nc.place + " -> " + nm + " | " + em);
        }
    }
    {
        const OT t = shipped_ot();
        const auto line = [&](const std::vector<std::string>& keys, const OT& x) {
            std::string ms;
            const auto m = tuning_messages(x);
            for (std::size_t i = 0; i < m.size(); ++i) ms += (i != 0U ? " | " : "") + m[i];
            v["tuning_messages"].push_back(py_list(keys) + " -> " + ms);
        };
        line({}, t);
        OT x = t;
        x.i["open_permille"] = 800;
        line({"open_permille"}, x);
        x = t;
        x.i["open_permille"] = 900;
        x.i["close_permille"] = 800;
        line({"close_permille", "open_permille"}, x);
        x = t;
        x.founders["border"] = {"ruler", "ruler"};
        line({"founders"}, x);
        x = t;
        x.founders["relic"] = {"king"};
        line({"founders"}, x);
        x = t;
        x.default_forms = {"The Order"};
        line({"default_forms"}, x);
        x = t;
        x.default_seat_forms = {"Keep"};
        line({"default_seat_forms"}, x);
        x = t;
        x.default_holy_forms = {"The Order of the {emblem}"};
        line({"default_holy_forms"}, x);
        x = t;
        x.rec["fate"] = {{"watch", 1}, {"exile", 1}, {"end", 0}};
        line({"fate"}, x);
        x.i["enabled"] = 0;
        line({"enabled", "fate"}, x);
        x = t;
        x.i["realm_orders_max"] = 9;
        line({"realm_orders_max"}, x);
        x = t;
        x.i["seat_spacing"] = -1;
        line({"seat_spacing"}, x);
        // r2: founders.hunt refuses `ruler` and a repeated word; found_permille and founders need `hunt`
        for (const std::vector<std::string>& hw : std::vector<std::vector<std::string>>{
                 {"ruler"}, {"hero", "champion", "ruler"}, {"hero", "hero"}, {}}) {
            x = t;
            x.founders["hunt"] = hw;
            line({"founders"}, x);
        }
        x = t;
        x.rec["found_permille"].erase("hunt");
        line({"found_permille"}, x);
    }
    for (const std::vector<std::string>& words : std::vector<std::vector<std::string>>{
             {"hero", "champion"}, {"champion", "hero"}, {"hero"}, {"champion"}}) {
        std::string ws;
        for (std::size_t i = 0; i < words.size(); ++i) ws += (i != 0U ? "," : "") + words[i];
        for (const auto& c : std::vector<std::array<std::int64_t, 7>>{{7, 7, 0, 1, 1, 0, 0}, {7, 0, 7, 1, 1, 0, 0},
                                                                     {7, 7, 0, 0, 1, 0, 0}, {7, 0, 7, 1, 2, 0, 0},
                                                                     {7, 7, 0, 1, 1, 1, 0}, {7, 0, 7, 1, 1, 0, 1},
                                                                     {7, 3, 5, 1, 1, 0, 0}, {0, 0, 0, 1, 1, 0, 0}}) {
            const std::int64_t fit = hunt_founder(words, c[0], c[1], c[2], c[3] != 0, c[4], c[5] != 0, c[6] != 0);
            std::string l = ws;
            for (const std::int64_t x : c) l += " " + d(x);
            v["hunt_founder"].push_back(l + " -> " + (fit < 0 ? std::string("-") : d(fit)));
        }
    }
    v["culture_messages"] = {"culture elven order holy form \"The Wardens\" has no {god} | culture elven order seat form "
                             "\"{place} Watch\" has no {emblem} | culture human order form \"The Knights\" has no {emblem}"};
    {
        const auto pins = [&](const std::vector<PinEv>& evs) { v["pins"].push_back(j(summary_pins_of(evs))); };
        pins({{1, "order_founded", 0, -1}, {2, "order_bereft", -1, -1}});
        std::vector<PinEv> a;
        for (std::int64_t i = 1; i < 9; ++i) a.push_back({i, "order_founded", 1, -1});
        pins(a);
        pins({{9, "order_seat_lost", -1, 1}, {3, "order_bereft", -1, -1}, {5, "order_founded", 2, -1},
              {7, "order_seat_lost", -1, 0}, {8, "order_founded", 0, -1}});
        std::vector<PinEv> b;
        for (std::int64_t i = 10; i < 13; ++i) b.push_back({i, "order_bereft", -1, -1});
        for (std::int64_t i = 1; i < 5; ++i) b.push_back({i, "order_seat_lost", -1, 1});
        pins(b);
    }
    return v;
}

}  // namespace fa04_f

namespace fa04_check {

namespace db = worldgen::db;
using fa03_f::d;
using p508_check::I;
using p508_check::null_at;
using p508_check::Row;
using p508_check::S;

inline constexpr std::int64_t GOD = 2, CIV = 3, SETTLEMENT = 4, FIGURE = 6, FACTION = 7, SITE = 9, ARTIFACT = 10;
inline constexpr std::int64_t BIG = std::int64_t{1} << 62;

// A world's rows: FA-03's World with the orders, seats and the relation rows of orders.
struct World {
    fa03_check::World x;
    std::map<std::int64_t, const Row*> orders, seats;

    [[nodiscard]] std::string key(std::int64_t e) const { return x.w.ev.count(e) != 0U ? x.key(e) : std::string(); }
    [[nodiscard]] std::int64_t one(std::int64_t e, const std::string& r) const { return x.w.ev.count(e) != 0U ? x.one(e, r) : 0; }
    [[nodiscard]] std::optional<std::int64_t> val(std::int64_t e, const std::string& k) const { return x.w.val(e, k); }
    [[nodiscard]] std::int64_t v(std::int64_t e, const std::string& k) const { return x.val(e, k); }
    [[nodiscard]] std::optional<std::int64_t> year(std::int64_t e) const {
        return x.w.ev.count(e) != 0U ? std::optional<std::int64_t>(x.w.ev.at(e).year) : std::nullopt;
    }
    [[nodiscard]] std::vector<std::int64_t> of(const std::string& k) const { return x.of(k); }
    [[nodiscard]] std::vector<std::int64_t> causes(std::int64_t e) const { return x.causes(e); }
    [[nodiscard]] std::vector<const Row*> rows(const std::string& kind) const {
        std::vector<const Row*> out;
        for (const Row* q : x.rel) {
            if (S(*q, 4) == kind) out.push_back(q);
        }
        return out;
    }
    [[nodiscard]] std::vector<const Row*> order_rows(const std::string& kind, std::int64_t o = 0) const {
        std::vector<const Row*> out;
        for (const Row* q : rows(kind)) {
            if (I(*q, 0) == FACTION && orders.count(I(*q, 1)) != 0U && (o == 0 || I(*q, 1) == o)) out.push_back(q);
        }
        return out;
    }
    [[nodiscard]] std::vector<std::int64_t> order_events(std::int64_t o = 0) const {
        std::vector<std::int64_t> out;
        for (const auto& [id, k] : fa04api::new_kinds()) {
            (void)id;
            for (const std::int64_t e : of(k)) {
                if (o == 0 || one(e, "order") == o) out.push_back(e);
            }
        }
        std::sort(out.begin(), out.end());
        return out;
    }
    [[nodiscard]] const Row* fig(std::int64_t f) const {
        const auto it = x.w.figure.find(f);
        return it == x.w.figure.end() ? nullptr : it->second;
    }
    [[nodiscard]] std::int64_t seat_order(std::int64_t sid) const {
        const auto it = seats.find(sid);
        return it == seats.end() ? 0 : one(I(*it->second, 10), "order");
    }
    [[nodiscard]] static bool in_force_year(const Row& q, std::int64_t y) {
        return I(q, 5) <= y && (null_at(q, 6) || I(q, 6) > y);
    }
    [[nodiscard]] std::int64_t serves_at(std::int64_t o, std::int64_t y) const {
        std::int64_t c = 0;
        for (const Row* q : order_rows("serves", o)) {
            if (in_force_year(*q, y)) c = I(*q, 3);
        }
        return c;
    }
    [[nodiscard]] std::int64_t serves_at_end(std::int64_t o) const {
        for (const Row* q : order_rows("serves", o)) {
            if (null_at(*q, 6)) return I(*q, 3);
        }
        return 0;
    }
};
inline bool in_force_event(const Row& q, std::int64_t e) { return I(q, 7) < e && (I(q, 8) == 0 || I(q, 8) > e); }

inline World rows_of(const std::string& path) {
    World w;
    w.x = fa03_check::rows_of(path);
    for (const auto& [id, f] : w.x.w.faction) {
        if (I(*f, 2) == fa04api::FACTION_ORDER) w.orders[id] = f;
    }
    for (const auto& [id, s] : w.x.w.site) {
        if (I(*s, 2) == fa04api::SITE_SEAT) w.seats[id] = s;
    }
    return w;
}

inline std::string rel_at(const Row& q) { return fa03_check::rel_at(q); }
inline std::string ev_at(std::int64_t e) { return "corrupt table 'event': row " + d(e) + ": "; }
inline std::string fac_at(std::int64_t o) { return "corrupt table 'faction': row " + d(o) + ": "; }
inline std::string site_at(std::int64_t s) { return "corrupt table 'site': row " + d(s) + ": "; }
inline bool is_battle(const std::string& k) {
    return k == "battle" || k == "battle_at_pass" || k == "allied_battle" || k == "battle_led";
}

// 13.2 O1 to O13 in the reference's order and messages.
inline std::vector<std::string> reader_problems(const World& w, bool first = false) {
    std::vector<std::string> out;
    const auto done = [&] { return first && !out.empty(); };
    for (const auto& [o, f] : w.orders) {
        const std::int64_t sub = I(*f, 13), god = I(*f, 4), fd = I(*f, 5), seat = I(*f, 6), fy = I(*f, 7), fe = I(*f, 8);
        const bool ok = sub >= 1 && sub <= 6 && (god != 0) == (sub == 3) && w.key(fe) == "order_founded" &&
                        w.one(fe, "order") == o && w.year(fe) == fy && w.val(fe, "charge") == sub &&
                        w.one(fe, "founder") == fd && w.seats.count(seat) != 0U && I(*w.seats.at(seat), 10) == fe;
        if (!ok) {
            out.push_back(fac_at(o) + "order fa" + d(o) + " columns do not fit its founding");
            if (done()) return out;
        }
    }
    for (const auto& [o, f] : w.orders) {
        const std::int64_t st = I(*f, 12), end = I(*f, 11), ee = I(*f, 10);
        bool ok = false;
        if (st != 1 && st != 3 && st != 4 && st != 5) {
            ok = false;
        } else if (st == 3) {
            const std::string k = w.key(ee);
            ok = end == 3 && w.one(ee, "order") == o && !null_at(*f, 9) && w.year(ee) == I(*f, 9) &&
                 ((k == "order_seat_lost" && w.val(ee, "outcome") == 1) || (k == "order_bereft" && w.val(ee, "outcome") == 2));
        } else {
            ok = end == 0 && null_at(*f, 9) && ee == 0;
        }
        if (!ok) {
            out.push_back(fac_at(o) + "order fa" + d(o) + " state does not fit its events");
            if (done()) return out;
        }
    }
    std::map<std::int64_t, std::int64_t> per;
    for (const Row* q : w.order_rows("sworn")) ++per[I(*q, 1)];
    for (const Row* q : w.rows("sworn")) {
        const std::int64_t o = I(*q, 1);
        const auto fi = I(*q, 0) == FACTION ? w.orders.find(o) : w.orders.end();
        bool ok = fi != w.orders.end() && per[o] == 1;
        if (ok) {
            const Row& f = *fi->second;
            const std::int64_t fe = I(f, 8);
            std::pair<std::int64_t, std::int64_t> want;
            switch (I(f, 13)) {
                case 1: want = {CIV, w.one(fe, "civilization")}; break;
                case 2: want = {SITE, w.one(fe, "site")}; break;
                case 3: want = {GOD, w.one(fe, "god")}; break;
                case 4: want = {SITE, w.one(fe, "guarded")}; break;  // L-O1
                case 5: want = {ARTIFACT, w.one(fe, "artifact")}; break;
                case 6: want = {CIV, w.one(fe, "civilization")}; break;   // r2: the hunt order is sworn to its realm
                default: want = {-1, -1};
            }
            ok = I(*q, 7) == fe && std::make_pair(I(*q, 2), I(*q, 3)) == want && (I(*q, 8) == 0 || I(*q, 8) == I(f, 10));
        }
        if (!ok) {
            out.push_back(rel_at(*q) + "sworn row of fa" + d(o) + " does not fit its oath");
            if (done()) return out;
        }
    }
    for (const auto& [o, f] : w.orders) {
        (void)f;
        if (per.count(o) == 0U) {
            out.push_back(fac_at(o) + "sworn row of fa" + d(o) + " does not fit its oath");
            if (done()) return out;
        }
    }
    for (const Row* q : w.rows("serves")) {
        const std::int64_t o = I(*q, 1);
        bool ok = I(*q, 0) == FACTION && w.orders.count(o) != 0U && I(*q, 2) == CIV;
        if (ok) {
            const std::int64_t s = I(*q, 7);
            const std::string k = w.key(s);
            ok = (k == "order_founded" && w.one(s, "order") == o && w.one(s, "civilization") == I(*q, 3)) ||
                 (k == "order_bereft" && w.val(s, "outcome") == 1 && w.one(s, "order") == o && w.one(s, "host") == I(*q, 3));
            const std::int64_t u = I(*q, 8);
            if (ok && u != 0) {
                const std::string ku = w.key(u);
                ok = w.one(u, "order") == o && ((ku == "order_bereft" && w.one(u, "civilization") == I(*q, 3)) ||
                                               (ku == "order_seat_lost" && w.val(u, "outcome") == 1));
            }
            if (ok) {
                for (const Row* q2 : w.order_rows("serves", o)) {
                    const std::int64_t u1 = I(*q, 8) != 0 ? I(*q, 8) : BIG, u2 = I(*q2, 8) != 0 ? I(*q2, 8) : BIG;
                    if (q2 != q && I(*q2, 7) < u1 && I(*q, 7) < u2) ok = false;
                }
            }
        }
        if (!ok) {
            out.push_back(rel_at(*q) + "serves row of fa" + d(o) + " does not fit its events");
            if (done()) return out;
        }
    }
    for (const Row* q : w.rows("chapter")) {
        const std::int64_t o = I(*q, 1);
        if (I(*q, 0) != FACTION || w.orders.count(o) == 0U) continue;
        const Row& f = *w.orders.at(o);
        const std::int64_t s = I(*q, 7), u = I(*q, 8);
        bool ok = I(f, 13) == 3 && w.key(s) == "order_chapter" && w.one(s, "order") == o && w.one(s, "settlement") == I(*q, 3);
        if (ok && u != 0) {
            const std::string ku = w.key(u);
            ok = u > s && (u == I(f, 10) || w.x.closes(u, I(*q, 3)) || ku == "faith_changed" || ku == "cult_adopted" ||
                           ku == "cult_suppressed" || ku == "cult_founded");
        }
        if (!ok) {
            out.push_back(rel_at(*q) + "order chapter since_event " + d(s) + " does not open it");
            if (done()) return out;
        }
    }
    for (const auto& [sid, s] : w.seats) {
        const std::int64_t oe = I(*s, 10);
        const std::string k = w.key(oe);
        bool ok = (k == "order_founded" || k == "order_seat_lost" || k == "order_bereft") && w.one(oe, "site") == sid &&
                  (k == "order_founded" ? w.x.ev_settlement(oe) == I(*s, 6) : I(*s, 6) != 0);
        if (ok) {
            const std::int64_t end = I(*s, 13), ee = I(*s, 12);
            if (end == 0) {
                ok = null_at(*s, 11) && ee == 0;
            } else if (end == fa04api::SITE_ABANDONED) {
                const auto oc = w.val(ee, "outcome");
                ok = w.key(ee) == "order_bereft" && (oc == 1 || oc == 2) && w.one(ee, "former") == sid;
            } else if (end == fa04api::SITE_TAKEN) {
                ok = w.key(ee) == "order_seat_lost" && w.one(ee, "former") == sid;
            } else {
                ok = false;
            }
            if (ok && end != 0) ok = !null_at(*s, 11) && w.year(ee) == I(*s, 11);
        }
        if (!ok) {
            out.push_back(site_at(sid) + "order seat si" + d(sid) + " does not fit its events");
            if (done()) return out;
        }
    }
    for (const std::int64_t e : w.of("order_founded")) {
        const std::int64_t ch = w.v(e, "charge"), fit = w.v(e, "fit"), fd = w.one(e, "founder"), c = w.one(e, "civilization");
        const Row* fr = w.fig(fd);
        const std::int64_t role = fit == 0 ? 1 : fit == 1 ? 4 : fit == 2 ? 6 : -1;
        bool ok = fr != nullptr && I(*fr, 3) == role && I(*fr, 6) == c && (w.one(e, "god") != 0) == (ch == 3) &&
                  (w.one(e, "artifact") != 0) == (ch == 5) && (w.one(e, "monster") != 0) == (ch == fa04api::HUNT) &&
                  (w.one(e, "foe") == 0 || ch == 1) && w.causes(e).size() == 1U;
        if (ok && ch == fa04api::HUNT) {   // r2: fit 1 or 2; the cause a 88 of this hero, realm and monster
            const std::int64_t x = w.causes(e)[0];
            ok = (fit == 1 || fit == 2) && w.key(x) == "monster_slain_by_hero" && w.one(x, "hero") == fd &&
                 w.one(x, "slayer") == c && w.one(x, "monster") == w.one(e, "monster");
        }
        if (!ok) {
            out.push_back(ev_at(e) + "order_founded e" + d(e) + " and its order disagree");
            if (done()) return out;
        }
    }
    std::set<std::pair<std::int64_t, std::int64_t>> seen;
    for (const std::int64_t e : w.of("order_fought")) {
        const std::int64_t o = w.one(e, "order"), c = w.one(e, "civilization"), en = w.one(e, "enemy");
        const auto cs = w.causes(e);
        bool ok = cs.size() == 1U;
        if (ok) {
            ok = false;
            for (const Row* q : w.order_rows("serves", o)) {
                if (I(*q, 3) == c && in_force_event(*q, e)) ok = true;
            }
        }
        if (ok) {
            const std::int64_t b = cs[0], win = w.one(b, "winner"), lose = w.one(b, "loser");
            ok = is_battle(w.key(b)) && std::set<std::int64_t>{win, lose} == std::set<std::int64_t>{c, en} &&
                 w.val(e, "won") == (c == win ? 1 : 0);
            std::int64_t war = 0;
            for (const std::int64_t x : w.causes(b)) {
                if (w.key(x) == "war_declared" && (war == 0 || x < war)) war = x;
            }
            ok = ok && war != 0 && seen.count({o, war}) == 0U;
            seen.insert({o, war});
        }
        if (!ok) {
            out.push_back(ev_at(e) + "order_fought e" + d(e) + " and its battle disagree");
            if (done()) return out;
        }
    }
    for (const std::int64_t e : w.of("order_seat_lost")) {
        const std::int64_t o = w.one(e, "order"), fo = w.one(e, "former"), si = w.one(e, "site"), oc = w.v(e, "outcome");
        const auto fi = w.orders.find(o);
        const bool opened = si != 0 && w.seats.count(si) != 0U && I(*w.seats.at(si), 10) == e;
        const bool ok = w.seats.count(fo) != 0U && I(*w.seats.at(fo), 13) == fa04api::SITE_TAKEN &&
                        I(*w.seats.at(fo), 12) == e && opened == (oc == 0) &&
                        (oc == 0 || (fi != w.orders.end() && I(*fi->second, 10) == e));
        if (!ok) {
            out.push_back(ev_at(e) + "order_seat_lost e" + d(e) + " and its seat disagree");
            if (done()) return out;
        }
    }
    for (const std::int64_t e : w.of("order_bereft")) {
        const std::int64_t o = w.one(e, "order"), c = w.one(e, "civilization"), ho = w.one(e, "host"), si = w.one(e, "site");
        const std::int64_t oc = w.v(e, "outcome");
        const Row* cv = w.x.civ(c);
        const auto y = w.year(e);
        bool ok = cv != nullptr && !null_at(*cv, 8) && y.has_value() && I(*cv, 8) <= *y;
        if (ok) {
            ok = false;
            for (const Row* q : w.order_rows("serves", o)) {
                if (I(*q, 3) == c && I(*q, 8) == e) ok = true;
            }
        }
        if (ok && oc == 1) {
            bool opened = false;
            for (const Row* q : w.order_rows("serves", o)) {
                if (I(*q, 3) == ho && I(*q, 7) == e) opened = true;
            }
            ok = ho != 0 && si != 0 && w.seats.count(si) != 0U && I(*w.seats.at(si), 10) == e && opened;
        } else if (ok && oc == 0) {
            const std::int64_t fo = w.one(e, "former");
            ok = ho == 0 && si == 0 && w.seats.count(fo) != 0U && I(*w.seats.at(fo), 13) == 0;
        } else if (ok) {
            const auto fi = w.orders.find(o);
            ok = fi != w.orders.end() && I(*fi->second, 10) == e;
        }
        if (!ok) {
            out.push_back(ev_at(e) + "order_bereft e" + d(e) + " and its rows disagree");
            if (done()) return out;
        }
    }
    for (const std::int64_t e : w.of("order_master")) {
        const std::int64_t o = w.one(e, "order"), fg = w.one(e, "figure"), c = w.one(e, "civilization"), fit = w.v(e, "fit");
        const Row* fr = w.fig(fg);
        const std::int64_t y = w.year(e).value_or(0);
        bool ok = fr != nullptr && I(*fr, 3) == (fit == 1 ? 4 : fit == 2 ? 6 : -1) && I(*fr, 6) == c &&
                  (null_at(*fr, 10) || I(*fr, 10) >= y);
        if (ok) {
            ok = false;
            for (const Row* q : w.order_rows("serves", o)) {
                if (I(*q, 3) == c && in_force_event(*q, e)) ok = true;
            }
        }
        if (!ok) {
            out.push_back(ev_at(e) + "order_master e" + d(e) + " and its figure disagree");
            if (done()) return out;
        }
    }
    for (const std::int64_t e : w.of("order_chapter")) {
        const std::int64_t o = w.one(e, "order"), c = w.one(e, "civilization"), u = w.one(e, "settlement"), g = w.one(e, "god");
        const auto fi = w.orders.find(o);
        std::vector<const Row*> rs;
        for (const Row* q : w.order_rows("chapter", o)) {
            if (I(*q, 7) == e) rs.push_back(q);
        }
        const bool ok = fi != w.orders.end() && I(*fi->second, 13) == 3 && g == I(*fi->second, 4) &&
                        w.x.owned_in(u, w.year(e).value_or(0), c) && rs.size() == 1U && I(*rs[0], 3) == u;
        if (!ok) {
            out.push_back(ev_at(e) + "order_chapter e" + d(e) + " and its row disagree");
            if (done()) return out;
        }
    }
    for (const auto& [o, f] : w.orders) {
        const std::int64_t st = I(*f, 12), s_end = w.serves_at_end(o);
        bool open_seat = false;
        for (const auto& [sid, s] : w.seats) {
            if (I(*s, 13) == 0 && w.seat_order(sid) == o) open_seat = true;
        }
        bool ok = false;
        if (st == 1) {
            ok = s_end == I(*f, 3);
        } else if (st == 4) {
            ok = s_end != 0 && s_end != I(*f, 3);
        } else if (st == 5) {
            ok = s_end == 0 && open_seat;
        } else {
            ok = s_end == 0;
        }
        if (!ok) {
            out.push_back(fac_at(o) + "order fa" + d(o) + " status " + d(st) + " does not fit its rows at the end");
            if (done()) return out;
        }
    }
    return out;
}

// 16 item 16 (r2) on rows (the reference's hunt_violations; reading R-T25 for "status 1" and "uncorrupted").
inline std::vector<std::string> hunt_violations(const World& w, std::int64_t yo) {
    std::vector<std::string> out;
    for (const std::int64_t e : w.of("order_founded")) {
        if (w.v(e, "charge") != fa04api::HUNT) continue;
        const std::int64_t o = w.one(e, "order"), fd = w.one(e, "founder"), c = w.one(e, "civilization"), m = w.one(e, "monster");
        const std::int64_t y = w.year(e).value_or(0);
        const auto cs = w.causes(e);
        const std::int64_t x = cs.size() == 1U ? cs[0] : 0;
        if (w.v(e, "fit") != 1 && w.v(e, "fit") != 2) out.push_back("16: e" + d(e) + " (hunt) has fit " + d(w.v(e, "fit")));
        if (x == 0 || w.key(x) != "monster_slain_by_hero" || w.year(x).value_or(-1) < yo || w.one(x, "slayer") != c ||
            w.one(x, "hero") != fd || w.one(x, "monster") != m) {
            out.push_back("16: e" + d(e) + " (hunt) does not cite its slaying");
        }
        const Row* fr = w.fig(fd);
        if (fr == nullptr ||
            (!null_at(*fr, 10) && (I(*fr, 10) < y || (I(*fr, 10) == y && I(*fr, 11) > 0 && I(*fr, 11) < e)))) {
            out.push_back("16: e" + d(e) + " (hunt) founder f" + d(fd) + " was not alive");
        }
        for (const char* k : {"exiled", "bearer_corrupted"}) {
            for (const std::int64_t q : w.of(k)) {
                if (q < e && w.one(q, "figure") == fd) {
                    out.push_back("16: e" + d(e) + " (hunt) founder f" + d(fd) + " was " + k + " before it");
                    break;
                }
            }
        }
        for (const auto& [o2, f2] : w.orders) {
            if (o2 == o || I(*f2, 8) > e || (I(*f2, 10) != 0 && I(*f2, 10) < e)) continue;
            std::int64_t q = 0;
            for (const char* k : {"order_founded", "order_master"}) {
                for (const std::int64_t z : w.of(k)) {
                    if (z < e && w.one(z, "order") == o2 && z > q) q = z;
                }
            }
            if (q != 0 && w.one(q, w.key(q) == "order_founded" ? "founder" : "figure") == fd) {
                out.push_back("16: e" + d(e) + " (hunt) founder f" + d(fd) + " is master of fa" + d(o2));
            }
        }
        const auto sw = w.order_rows("sworn", o);
        if (sw.size() != 1U || I(*sw[0], 2) != CIV || I(*sw[0], 3) != c) {
            out.push_back("16: fa" + d(o) + " (hunt) is not sworn to c" + d(c));
        }
    }
    return out;
}

// 16 on rows (the reference's `violations`; reading R-T7 for item 4).
inline std::vector<std::string> violations(const World& w, const fa04api::Tuning& t) {
    std::vector<std::string> out;
    const std::int64_t E = w.x.E();
    const auto [yo, yc] = fa04_f::windows(E, t.at("open_permille"), t.at("close_permille"));
    const auto f136 = w.of("order_founded");
    if (t.at("enabled") == 1 && f136.empty() && yc <= E - 1) {
        for (const auto& [c, r] : w.x.w.civ) {
            (void)r;
            if (w.x.live_at(c, yc)) {
                out.push_back("1: no order in a world with a live realm at Y_close " + d(yc));
                break;
            }
        }
    }
    for (const auto& [o, f] : w.orders) {
        if (I(*f, 5) == 0 || w.one(I(*f, 8), "founder") != I(*f, 5)) out.push_back("2: fa" + d(o) + " has no founder of its 136");
        if (w.order_rows("sworn", o).size() != 1U) out.push_back("2: fa" + d(o) + " has not one sworn row");
        if (w.seats.count(I(*f, 6)) == 0U) out.push_back("2: fa" + d(o) + " has no first seat");
    }
    for (const std::int64_t e : f136) {
        const std::int64_t y = w.year(e).value_or(0);
        std::int64_t lo = yo, hi = yc;
        // FA-05 10 (C1, generator 0.42.0): with late_window 1 a realm whose race awoke after Y_open has its own window
        // A + (E - A) * permille / 1000 (FA-05 14 item 9); a tuning without the field keeps FA-04's.
        if (const auto lw = t.i.find("late_window"); lw != t.i.end() && lw->second == 1) {
            const std::int64_t c = w.one(e, "civilization");
            const auto cv = w.x.w.civ.find(c);
            if (cv != w.x.w.civ.end()) {
                const auto rc = w.x.race.find(I(*cv->second, 2));
                if (rc != w.x.race.end() && !null_at(*rc->second, 10) && I(*rc->second, 10) > yo) {
                    const std::int64_t A = I(*rc->second, 10);
                    lo = A + (E - A) * t.at("open_permille") / 1000;
                    hi = A + (E - A) * t.at("close_permille") / 1000;
                }
            }
        }
        if (w.v(e, "record") == 0 && !(lo <= y && y < hi)) {
            out.push_back("3: e" + d(e) + " (record 0) in " + d(y) + " outside [" + d(lo) + ", " + d(hi) + ")");
        }
        if (w.v(e, "record") == 1 && f136.size() > 1U && e != f136.front()) {
            out.push_back("3: record founding e" + d(e) + " is not the world's first order");
        }
    }
    if (static_cast<std::int64_t>(f136.size()) > t.at("world_orders_max")) {
        out.push_back("4: " + d(static_cast<std::int64_t>(f136.size())) + " orders founded");
    }
    for (const std::int64_t e : f136) {
        if (w.v(e, "record") == 1) continue;
        const std::int64_t c = w.one(e, "civilization"), ch = w.v(e, "charge");
        std::int64_t n = 0;
        bool same = false;
        for (const auto& [o, f] : w.orders) {
            if (I(*f, 8) >= e) continue;
            for (const Row* q : w.order_rows("serves", o)) {
                if (I(*q, 3) == c && in_force_event(*q, e)) {
                    ++n;
                    same = same || I(*f, 13) == ch;
                }
            }
        }
        if (n >= t.at("realm_orders_max")) out.push_back("4: e" + d(e) + " founded for c" + d(c) + " serving " + d(n) + " orders");
        if (same) out.push_back("4: e" + d(e) + " founded a second order of charge " + d(ch) + " for c" + d(c));
    }
    std::set<std::int64_t> years = {E};
    for (const std::int64_t e : w.order_events()) years.insert(w.year(e).value_or(0));
    for (const std::int64_t y : years) {
        std::map<std::int64_t, std::int64_t> towns;
        for (const auto& [sid, s] : w.seats) {
            if (I(*s, 6) != 0 && I(*s, 9) <= y && (null_at(*s, 11) || I(*s, 11) > y)) ++towns[I(*s, 6)];
        }
        for (const auto& [u, n] : towns) {
            if (n > 1) out.push_back("5: s" + d(u) + " holds " + d(n) + " seats in " + d(y));
        }
        for (const auto& [o, f] : w.orders) {
            (void)f;
            std::int64_t n = 0;
            for (const Row* q : w.order_rows("chapter", o)) n += World::in_force_year(*q, y) ? 1 : 0;
            if (n > t.at("chapter_max")) out.push_back("10: fa" + d(o) + " holds " + d(n) + " chapters in " + d(y));
        }
    }
    for (const auto& [o, f] : w.orders) {
        const auto sv = w.order_rows("serves", o);
        for (std::size_t a = 0; a < sv.size(); ++a) {
            for (std::size_t b = a + 1; b < sv.size(); ++b) {
                const std::int64_t ua = I(*sv[a], 8) != 0 ? I(*sv[a], 8) : BIG, ub = I(*sv[b], 8) != 0 ? I(*sv[b], 8) : BIG;
                if (I(*sv[a], 7) < ub && I(*sv[b], 7) < ua) out.push_back("6: two serves rows of fa" + d(o) + " overlap");
            }
        }
        for (const Row* q : sv) {
            const Row* cv = w.x.civ(I(*q, 3));
            if (cv != nullptr && !null_at(*cv, 8) && I(*cv, 8) < E - 1 && I(*q, 8) == 0) {
                out.push_back("6: fa" + d(o) + " still serves c" + d(I(*q, 3)));
            }
        }
        std::vector<const Row*> opened;
        for (const auto& [sid, s] : w.seats) {
            if (w.seat_order(sid) == o) opened.push_back(s);
        }
        const std::int64_t end_y = null_at(*f, 9) ? E : I(*f, 9);
        std::set<std::int64_t> ys = {end_y - 1};
        for (const Row* s : opened) ys.insert(I(*s, 9));
        for (const std::int64_t y : ys) {
            if (y < I(*f, 7) || y >= end_y) continue;
            std::int64_t n = 0;
            for (const Row* s : opened) n += (I(*s, 9) <= y && (null_at(*s, 11) || I(*s, 11) > y)) ? 1 : 0;
            if (n != 1) out.push_back("5: fa" + d(o) + " holds " + d(n) + " open seats in " + d(y));
        }
        if (I(*f, 12) == fa04api::WATCH) {
            bool any = false;
            for (const Row* s : opened) any = any || I(*s, 13) == 0;
            if (!any) out.push_back("7: fa" + d(o) + " keeps watch with no open seat");
        }
    }
    for (const std::string& h : hunt_violations(w, yo)) out.push_back(h);
    std::vector<const Row*> wild;
    for (const auto& [sid, s] : w.seats) {
        if (I(*s, 6) == 0) wild.push_back(s);
    }
    for (std::size_t a = 0; a < wild.size(); ++a) {
        for (std::size_t b = 0; b < a; ++b) {
            const Row& A = *wild[a];
            const Row& B = *wild[b];
            if (null_at(B, 11) || I(B, 11) > I(A, 9)) {
                if (fa04_f::chebyshev({I(A, 4), I(A, 5)}, {I(B, 4), I(B, 5)}) <= t.at("seat_spacing")) {
                    out.push_back("5: wild seat si" + d(I(A, 0)) + " within spacing of si" + d(I(B, 0)));
                }
            }
        }
    }
    std::map<std::string, std::int64_t> names;
    for (const auto& [o, f] : w.orders) {
        ++names[S(*f, 1)];
        if (fa04_f::repeats_word(S(*f, 1))) out.push_back("11: fa" + d(o) + " repeats a word");
        if (I(*f, 13) == 3) {
            const auto g = w.x.w.god.find(I(*f, 4));
            if (g != w.x.w.god.end() && S(*f, 1).find(S(*g->second, 1)) == std::string::npos) {
                out.push_back("11: holy order fa" + d(o) + " lacks its god's name");
            }
        }
    }
    for (const auto& [sid, s] : w.seats) {
        ++names[S(*s, 1)];
        if (fa04_f::repeats_word(S(*s, 1))) out.push_back("11: si" + d(sid) + " repeats a word");
    }
    for (const auto& [n, k] : names) {
        if (k > 1) out.push_back("11: " + n + " named " + d(k) + " times");
    }
    return out;
}

// The draw-level checks: 153 (136 with record 0), 157 (140), 158 (141), 156 (139 with outcome 0 or 1).
inline std::vector<std::string> draw_problems(const World& w, const fa04api::Tuning& t,
                                              std::map<std::string, std::int64_t>* drawn = nullptr) {
    std::vector<std::string> out;
    const std::uint64_t seed = w.x.seed;
    const auto Lq = [&](std::int64_t e) {
        return w.x.quiet(e) ? w.x.phase_end(e) - w.year(e).value_or(0) + 1 : fa04_f::NONE_L;
    };
    const auto count = [&](const std::string& s) {
        if (drawn != nullptr) ++(*drawn)[s];
    };
    for (const std::int64_t e : w.of("order_founded")) {
        if (w.v(e, "record") == 1) continue;
        const std::int64_t c = w.one(e, "civilization"), ch = w.v(e, "charge");
        const auto cs = w.causes(e);
        const std::int64_t x = cs.empty() ? 0 : cs[0];
        count("hist.orders.found");
        const fa04_f::U u = fa04_f::D(seed, "hist.orders.found", w.year(e).value_or(0), x, c, ch);
        if (!fa04_f::chance_pm(u, t.rec("found_permille", fa04api::charges().at(static_cast<std::size_t>(ch - 1))))) {
            out.push_back("153: e" + d(e) + " fails its draw");
        }
    }
    for (const std::int64_t e : w.of("order_master")) {
        count("hist.orders.master");
        const fa04_f::U u = fa04_f::D(seed, "hist.orders.master", w.year(e).value_or(0), w.one(e, "order"), 0, 0);
        if (!fa04_f::chance_pm(u, fa04_f::quiet_p(t.at("master_permille"), Lq(e)))) out.push_back("157: e" + d(e) + " fails its draw");
    }
    for (const std::int64_t e : w.of("order_chapter")) {
        count("hist.orders.chapter");
        const fa04_f::U u = fa04_f::D(seed, "hist.orders.chapter", w.year(e).value_or(0), w.one(e, "order"),
                                      w.one(e, "civilization"), 0);
        if (!fa04_f::chance_pm(u, fa04_f::quiet_p(t.at("chapter_permille"), Lq(e)))) out.push_back("158: e" + d(e) + " fails its draw");
    }
    const fa04_f::Fate fz{t.rec("fate", "watch"), t.rec("fate", "exile"), t.rec("fate", "end")};
    for (const std::int64_t e : w.of("order_bereft")) {
        const std::int64_t oc = w.v(e, "outcome");
        if (oc == 2) continue;
        const auto cs = w.causes(e);
        count("hist.orders.fate");
        const fa04_f::U u = fa04_f::D(seed, "hist.orders.fate", w.year(e).value_or(0), w.one(e, "order"),
                                      cs.empty() ? 0 : cs[0], 0);
        bool any = false;
        for (const bool wok : {true, false}) {
            for (const std::int64_t host : {std::int64_t{1}, std::int64_t{0}}) {
                if (oc == 1 && host == 0) continue;
                if (oc == 0 && !wok) continue;
                any = any || fa04_f::fate_outcome(wok, host, fz, u).first == oc;
            }
        }
        if (!any) out.push_back("156: e" + d(e) + " outcome " + d(oc) + " fails its draw");
    }
    return out;
}

inline std::vector<std::int64_t> summary_pins(const World& w) {
    std::vector<fa04_f::PinEv> evs;
    for (const std::int64_t e : w.of("order_bereft")) evs.push_back({e, "order_bereft", -1, -1});
    for (const std::int64_t e : w.of("order_founded")) evs.push_back({e, "order_founded", w.v(e, "fit"), -1});
    for (const std::int64_t e : w.of("order_seat_lost")) evs.push_back({e, "order_seat_lost", -1, w.v(e, "outcome")});
    return fa04_f::summary_pins_of(evs);
}

// 14.1 item 7 from rows (the reference's stats_of_tables).
inline std::vector<std::pair<std::string, std::string>> stats(const World& w) {
    const auto f136 = w.of("order_founded");
    const auto cnt = [&](const std::vector<std::int64_t>& es, const std::string& k, std::int64_t x) {
        std::int64_t n = 0;
        for (const std::int64_t e : es) n += w.v(e, k) == x ? 1 : 0;
        return n;
    };
    const auto slash = [](const std::vector<std::int64_t>& xs) {
        std::string s;
        for (std::size_t i = 0; i < xs.size(); ++i) s += (i != 0U ? "/" : "") + d(xs[i]);
        return s;
    };
    std::vector<std::int64_t> st;
    for (const std::int64_t s : {fa04api::SERVING, fa04api::EXILE, fa04api::WATCH, fa04api::DISBANDED}) {
        std::int64_t n = 0;
        for (const auto& [o, f] : w.orders) {
            (void)o;
            n += I(*f, 12) == s ? 1 : 0;
        }
        st.push_back(n);
    }
    const auto b = w.of("order_bereft");
    const auto sl = w.of("order_seat_lost");
    std::int64_t ch_end = 0;
    for (const Row* q : w.order_rows("chapter")) ch_end += null_at(*q, 6) ? 1 : 0;
    return {{"orders_founded", d(static_cast<std::int64_t>(f136.size()))},
            {"orders_by_charge", slash({cnt(f136, "charge", 1), cnt(f136, "charge", 2), cnt(f136, "charge", 3),
                                        cnt(f136, "charge", 4), cnt(f136, "charge", 5), cnt(f136, "charge", 6)})},
            {"orders_by_fit", slash({cnt(f136, "fit", 0), cnt(f136, "fit", 1), cnt(f136, "fit", 2)})},
            {"orders_record", d(cnt(f136, "record", 1))},
            {"orders_at_end", slash(st)},
            {"order_fates", slash({cnt(b, "outcome", 0), cnt(b, "outcome", 1), cnt(b, "outcome", 2)})},
            {"order_seats_lost", slash({cnt(sl, "outcome", 0), cnt(sl, "outcome", 1)})},
            {"orders_fought", d(static_cast<std::int64_t>(w.of("order_fought").size()))},
            {"order_masters", d(static_cast<std::int64_t>(w.of("order_master").size()))},
            {"order_chapters_opened", d(static_cast<std::int64_t>(w.of("order_chapter").size()))},
            {"order_chapters_at_end", d(ch_end)},
            {"order_events", d(static_cast<std::int64_t>(w.order_events().size()))},
            {"order_summary_pinned", d(static_cast<std::int64_t>(summary_pins(w).size()))}};
}

// R-T7: orders serving a realm beyond realm_orders_max, or two of one charge, at some year (an exile's doing).
inline std::int64_t exile_over_cap(const World& w, const fa04api::Tuning& t) {
    std::int64_t n = 0;
    std::set<std::int64_t> years;
    for (const std::int64_t e : w.order_events()) years.insert(w.year(e).value_or(0));
    for (const std::int64_t y : years) {
        std::map<std::int64_t, std::vector<std::int64_t>> by;
        for (const auto& [o, f] : w.orders) {
            const std::int64_t c = w.serves_at(o, y);
            if (c != 0) by[c].push_back(I(*f, 13));
        }
        for (const auto& [c, chs] : by) {
            (void)c;
            const std::set<std::int64_t> u(chs.begin(), chs.end());
            n += (static_cast<std::int64_t>(chs.size()) > t.at("realm_orders_max") || u.size() != chs.size()) ? 1 : 0;
        }
    }
    return n;
}

}  // namespace fa04_check
