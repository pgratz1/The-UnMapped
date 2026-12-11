#pragma once

// FA-02 (docs/specs/fa-02-faiths.md r2): the C++ port of fa_02_faiths_reference.py's formulas and rows checks.
//   - fa02_f: the arithmetic of 1, 4 to 7, 10.2 and 11.1 and the formula vectors of worldgen/tests/golden/
//     fa-02-faiths.txt (runs before integration: it checks the port against the reference);
//   - fa02_check: the rows of a world file (WorldReader::table_rows, no new row type), the reader checks F1 to F10 of
//     12.2 with their exact messages (reading F-T7's order), the invariants of 15 that rows show (1 to 7, 9), the
//     stats of 13.1 item 8 and the reads of 13.2, as the reference computes them.

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "fa_02_api.hpp"
#include "p5_08_checks.hpp"

namespace fa02_f {

inline constexpr std::int64_t CHAIN_BOUND = 1000000;
using Rec = std::vector<std::int64_t>;   // a temper record, five values in tempers() order

inline std::int64_t chain(std::int64_t base, const std::vector<std::int64_t>& fs, std::int64_t cap) {
    std::int64_t p = base;
    for (const std::int64_t f : fs) p = std::min(CHAIN_BOUND, p * f / 1000);
    return std::min(p, cap);
}
inline std::int64_t quiet_p(std::int64_t p, std::int64_t L) { return std::min<std::int64_t>(1000, p * L); }
inline std::int64_t trec(const Rec& r, std::int64_t tau) {   // tau -1: steady
    return r[tau >= 0 && tau <= 4 ? static_cast<std::size_t>(tau) : 0U];
}
// L = 0: a tick step (T4); L > 0: a quiet step of L years.
inline std::int64_t spread_p(std::int64_t spread, std::int64_t affinity, std::int64_t L = 0) {
    const std::int64_t p = spread * affinity / 1000;
    return L == 0 ? p : quiet_p(p, L);
}
struct T {   // the fields the formulas read
    std::int64_t adopt = 15, convert = 8, uncover = 3, overlord = 2000, convert_regard = 100, convert_margin = 50,
                 convert_min_years = 200;
    Rec temper_convert = {600, 1000, 1000, 1300, 800}, temper_suppress = {1000, 1500, 500, 1000, 1300};
};
inline std::int64_t adopt_p(const T& t, std::int64_t tau_factor, bool lean, std::int64_t L = 0) {
    std::vector<std::int64_t> fs = {tau_factor};
    if (lean) fs.push_back(t.overlord);
    const std::int64_t p = chain(t.adopt, fs, 1000);
    return L == 0 ? p : quiet_p(p, L);
}
inline std::int64_t convert_p(const T& t, std::int64_t tau, bool lean, std::int64_t L = 0) {
    std::vector<std::int64_t> fs = {trec(t.temper_convert, tau)};
    if (lean) fs.push_back(t.overlord);
    const std::int64_t p = chain(t.convert, fs, 1000);
    return L == 0 ? p : quiet_p(p, L);
}
inline std::int64_t uncover_p(const T& t, std::int64_t tau, std::int64_t L = 0) {
    const std::int64_t p = chain(t.uncover, {trec(t.temper_suppress, tau)}, 1000);
    return L == 0 ? p : quiet_p(p, L);
}
// 5.2: the number of the first condition that fails, 0 when eligible.
inline std::int64_t convert_eligible(const T& t, std::int64_t F, std::int64_t k, bool moved, std::int64_t Y,
                                     std::int64_t faith_since, bool capital_ok, std::int64_t Rk, std::int64_t Rg2) {
    if (!(F != 0 && F != k && !moved)) return 1;
    if (Y - faith_since < t.convert_min_years) return 2;
    if (!capital_ok) return 3;
    if (!(Rk >= t.convert_regard && Rk >= Rg2 + t.convert_margin)) return 4;
    return 0;
}
// 4: Lambda(a): partners (with their events), then with vassal_faith 1 the overlord and the vassals not listed, each
// with its bond event; ascending civilization.
inline std::vector<std::pair<std::int64_t, std::int64_t>> link_list(
    const std::vector<std::pair<std::int64_t, std::int64_t>>& partners, std::int64_t overlord,
    const std::vector<std::int64_t>& vassals, const std::map<std::int64_t, std::int64_t>& bond_event,
    std::int64_t vassal_faith) {
    std::map<std::int64_t, std::int64_t> d(partners.begin(), partners.end());
    if (vassal_faith == 1) {
        if (overlord != 0 && d.count(overlord) == 0U) d[overlord] = bond_event.at(0);   // key 0: the realm's own bond
        for (const std::int64_t v : vassals) {
            if (d.count(v) == 0U) d[v] = bond_event.at(v);
        }
    }
    return {d.begin(), d.end()};
}
// 6: the temple towns first (given order, ascending temple site id), then (population desc, id asc).
inline std::vector<std::int64_t> town_order(const std::vector<std::pair<std::int64_t, std::int64_t>>& towns,
                                            const std::vector<std::int64_t>& temple_towns) {
    std::set<std::int64_t> ids, seen;
    for (const auto& [u, p] : towns) ids.insert(u);
    std::vector<std::int64_t> out;
    for (const std::int64_t u : temple_towns) {
        if (ids.count(u) != 0U && seen.insert(u).second) out.push_back(u);
    }
    std::vector<std::pair<std::int64_t, std::int64_t>> rest;
    for (const auto& [u, p] : towns) {
        if (seen.count(u) == 0U) rest.emplace_back(u, p);
    }
    std::sort(rest.begin(), rest.end(), [](const auto& a, const auto& b) {
        return a.second != b.second ? a.second > b.second : a.first < b.first;
    });
    for (const auto& [u, p] : rest) out.push_back(u);
    return out;
}
inline std::int64_t telling_hidden(std::int64_t k, std::int64_t u) { return (k + u) % 3; }
inline std::int64_t telling_changed(std::int64_t c, std::int64_t k) { return (c + k) % 3; }
inline std::int64_t telling_uncovered(std::int64_t u, std::int64_t o) { return (u + o) % 3; }

// 10.2's bounds and pantheon_hidden on a full set of values (absent: the shipped value).
inline std::vector<std::string> tuning_messages(const std::map<std::string, std::int64_t>& edits) {
    std::vector<std::string> out;
    std::map<std::string, std::int64_t> v;
    for (const fa02api::Field& f : fa02api::fields()) {
        if (!f.record) v[f.name] = f.shipped[0];
    }
    for (const auto& [k, x] : edits) v[k] = x;
    for (const fa02api::Field& f : fa02api::fields()) {
        if (f.record) continue;
        const std::int64_t x = v.at(f.name);
        if (x < f.lo || x > f.hi) {
            out.push_back(f.name + " " + std::to_string(x) + " outside [" + std::to_string(f.lo) + ", " +
                          std::to_string(f.hi) + "]");
        }
    }
    if (!out.empty()) return out;
    if (v.at("hidden_permille") > 0 && v.at("hidden_towns_max") == 0) {
        out.push_back("hidden_permille " + std::to_string(v.at("hidden_permille")) + " needs hidden_towns_max above 0");
    }
    return out;
}

// The vectors of the golden file, in the reference's plain form.
inline std::string j(const std::vector<std::int64_t>& xs) {
    if (xs.empty()) return "-";
    std::string s;
    for (std::size_t i = 0; i < xs.size(); ++i) s += (i != 0U ? " " : "") + std::to_string(xs[i]);
    return s;
}
inline std::string jp(const std::vector<std::pair<std::int64_t, std::int64_t>>& xs) {
    if (xs.empty()) return "-";
    std::string s;
    for (std::size_t i = 0; i < xs.size(); ++i) {
        s += (i != 0U ? " " : "") + std::to_string(xs[i].first) + ":" + std::to_string(xs[i].second);
    }
    return s;
}
inline std::string Ls(std::int64_t L) { return L == 0 ? "-" : std::to_string(L); }
inline std::string d(std::int64_t x) { return std::to_string(x); }

inline std::map<std::string, std::vector<std::string>> vectors() {
    const T t;
    std::map<std::string, std::vector<std::string>> v;
    const std::vector<std::vector<std::int64_t>> fss = {{}, {1000}, {600, 2000}, {4000, 4000, 4000}, {1300, 2000}};
    for (const std::int64_t b : {0, 1, 8, 300, 1000, 999999}) {
        for (const auto& fs : fss) {
            for (const std::int64_t cap : {1000, 600}) {
                v["chain"].push_back(d(b) + " " + j(fs) + " " + d(cap) + " -> " + d(chain(b, fs, cap)));
            }
        }
    }
    for (const std::int64_t sp : {0, 6, 20, 300, 1000}) {
        for (const std::int64_t a : {0, 250, 1000, 1500}) {
            for (const std::int64_t L : {0, 1, 7, 50}) {
                v["spread_p"].push_back(d(sp) + " " + d(a) + " " + Ls(L) + " -> " + d(spread_p(sp, a, L)));
            }
        }
    }
    for (const std::int64_t ad : {0, 15, 300}) {
        for (const std::int64_t tf : {500, 1000, 1500}) {
            for (const int lean : {0, 1}) {
                for (const std::int64_t L : {0, 9}) {
                    T x = t;
                    x.adopt = ad;
                    v["adopt_p"].push_back(d(ad) + " " + d(tf) + " " + d(lean) + " " + Ls(L) + " -> " +
                                           d(adopt_p(x, tf, lean != 0, L)));
                }
            }
        }
    }
    for (const std::int64_t cp : {0, 8, 300, 1000}) {
        for (const std::int64_t tau : {-1, 0, 1, 2, 3, 4}) {
            for (const int lean : {0, 1}) {
                for (const std::int64_t L : {0, 3}) {
                    T x = t;
                    x.convert = cp;
                    v["convert_p"].push_back(d(cp) + " " + d(tau) + " " + d(lean) + " " + Ls(L) + " -> " +
                                             d(convert_p(x, tau, lean != 0, L)));
                }
            }
        }
    }
    for (const std::int64_t up : {0, 3, 200, 1000}) {
        for (const std::int64_t tau : {-1, 0, 1, 2, 3, 4}) {
            for (const std::int64_t L : {0, 400}) {
                T x = t;
                x.uncover = up;
                v["uncover_p"].push_back(d(up) + " " + d(tau) + " " + Ls(L) + " -> " + d(uncover_p(x, tau, L)));
            }
        }
    }
    const std::int64_t ce[][7] = {{0, 2, 0, 0, 1, 200, 0},    {2, 2, 0, 0, 1, 200, 0},    {1, 2, 1, 0, 1, 200, 0},
                                  {1, 2, 0, 1850, 1, 200, 0}, {1, 2, 0, 1800, 1, 200, 0}, {1, 2, 0, 0, 0, 200, 0},
                                  {1, 2, 0, 0, 1, 99, 0},     {1, 2, 0, 0, 1, 100, 51},   {1, 2, 0, 0, 1, 100, 50},
                                  {1, 2, 0, 0, 1, 150, 100}};
    for (const auto& r : ce) {
        std::string s;
        for (std::size_t i = 0; i < 7U; ++i) s += (i != 0U ? " " : "") + d(r[i]);
        v["convert_eligible"].push_back(
            s + " -> " + d(convert_eligible(t, r[0], r[1], r[2] != 0, 2000, r[3], r[4] != 0, r[5], r[6])));
    }
    using P = std::vector<std::pair<std::int64_t, std::int64_t>>;
    const std::vector<std::pair<P, std::vector<std::int64_t>>> to = {
        {{{1, 100}, {2, 300}, {3, 300}, {4, 50}}, {}}, {{{1, 100}, {2, 300}, {3, 300}}, {3, 1}},
        {{{5, 10}, {6, 10}}, {9, 6}}, {{}, {1}}, {{{7, 0}, {8, 0}, {9, 5}}, {8, 8}}};
    for (const auto& [towns, temples] : to) {
        v["town_order"].push_back(jp(towns) + " | " + j(temples) + " -> " + j(town_order(towns, temples)));
    }
    struct LL {
        P partners;
        std::int64_t ov;
        std::vector<std::int64_t> vas;
        std::int64_t vf;
    };
    const std::vector<LL> ll = {{{{3, 11}, {5, 0}}, 0, {}, 1}, {{{3, 11}}, 3, {}, 1}, {{{3, 11}}, 4, {2, 7}, 1},
                                {{{3, 11}}, 4, {2, 7}, 0},     {{}, 9, {1}, 1},       {{{2, 40}}, 0, {2}, 1}};
    for (const LL& x : ll) {
        std::map<std::int64_t, std::int64_t> bond = {{0, 100}};
        for (const std::int64_t q : x.vas) bond[q] = 100 + q;
        v["link_list"].push_back(jp(x.partners) + " | " + d(x.ov) + " | " + j(x.vas) + " | " + d(x.vf) + " -> " +
                                 jp(link_list(x.partners, x.ov, x.vas, bond, x.vf)));
    }
    for (std::int64_t a = 0; a < 7; ++a) {
        for (std::int64_t b = 0; b < 7; ++b) {
            v["tellings"].push_back(d(a) + " " + d(b) + " -> " + d(telling_hidden(a, b)) + " " +
                                    d(telling_changed(a, b)) + " " + d(telling_uncovered(a, b)));
        }
    }
    const std::vector<std::map<std::string, std::int64_t>> tm = {
        {}, {{"spread_step_max", 0}}, {{"spread_step_max", 17}}, {{"uncover_min_years", 0}}, {{"hidden_towns_max", 9}},
        {{"hidden_permille", 1}, {"hidden_towns_max", 0}}, {{"overlord_faith_permille", 4001}},
        {{"convert_permille", 1001}}};
    for (const auto& e : tm) {
        std::string a, b;
        for (const auto& [k, x] : e) a += (a.empty() ? "" : " ") + k + "=" + d(x);
        for (const std::string& m : tuning_messages(e)) b += (b.empty() ? "" : " | ") + m;
        v["tuning_messages"].push_back((a.empty() ? "-" : a) + " -> " + (b.empty() ? "-" : b));
    }
    return v;
}

}  // namespace fa02_f

namespace fa02_check {

namespace db = worldgen::db;
using p508_check::I;
using p508_check::null_at;
using p508_check::Row;
using p508_check::S;
inline std::string n(std::int64_t v) { return std::to_string(v); }

inline constexpr std::int64_t FACTION = 7, SETTLEMENT = 4, CIV = 3, SANCTUM = 7, TEMPLE = 6;
inline constexpr std::int64_t PRESENT = 1, HIDDEN = 2, ENDED = 3, NONE = -1;

// A world's rows: P5-08's indexes and the tables FA-02 reads besides.
struct World {
    p508_check::World w;
    std::map<std::int64_t, std::vector<const Row*>> census;   // settlement -> rows ascending year
    std::map<std::int64_t, const Row*> race, art, akind;
    std::map<std::int64_t, std::vector<const Row*>> hold;
    std::vector<const Row*> rel;                              // every relation row, key order

    [[nodiscard]] std::vector<const Row*> rows(const std::string& kind) const {
        std::vector<const Row*> out;
        for (const Row* q : rel) {
            if (S(*q, 4) == kind) out.push_back(q);
        }
        return out;
    }
    [[nodiscard]] std::string key(std::int64_t e) const { return w.kind_of(e); }
    [[nodiscard]] std::int64_t one(std::int64_t e, const std::string& r) const { return w.one(e, r); }
    [[nodiscard]] std::int64_t val(std::int64_t e, const std::string& k) const { return w.val(e, k).value_or(NONE); }
    [[nodiscard]] std::int64_t year(std::int64_t e) const { return w.year(e); }
    [[nodiscard]] std::vector<std::int64_t> causes(std::int64_t e) const {
        const auto it = w.ev.find(e);
        return it == w.ev.end() ? std::vector<std::int64_t>{} : it->second.causes;
    }
    [[nodiscard]] bool cites(std::int64_t e, std::int64_t c) const {
        const auto cs = causes(e);
        return std::find(cs.begin(), cs.end(), c) != cs.end();
    }
    [[nodiscard]] std::vector<std::int64_t> of(const std::string& k) const { return w.of(k); }
    [[nodiscard]] std::int64_t owner_at(std::int64_t u, std::int64_t y) const {
        std::int64_t o = 0;
        const auto it = census.find(u);
        if (it == census.end()) return 0;
        for (const Row* r : it->second) {
            if (I(*r, 1) > y) break;
            o = I(*r, 2);
        }
        return o;
    }
    [[nodiscard]] bool owned_in(std::int64_t u, std::int64_t y, std::int64_t c) const {   // reading F-T16
        return owner_at(u, y) == c || owner_at(u, y - 1) == c;
    }
    [[nodiscard]] std::int64_t civ_camp(std::int64_t c) const {
        const auto it = w.civ.find(c);
        if (it == w.civ.end()) return -1;
        const auto r = race.find(I(*it->second, 2));
        return r == race.end() ? -1 : I(*r->second, 5);
    }
    [[nodiscard]] std::int64_t god_camp(std::int64_t g) const {
        const auto it = w.god.find(g);
        return it == w.god.end() ? -1 : I(*it->second, 2);
    }
    [[nodiscard]] std::int64_t faction_god(std::int64_t k) const {
        const auto it = w.faction.find(k);
        return it == w.faction.end() ? 0 : I(*it->second, 4);
    }
};

inline bool open(const Row& q) { return null_at(q, 6); }
inline bool in_force_event(const Row& q, std::int64_t x) { return I(q, 7) < x && (I(q, 8) == 0 || I(q, 8) > x); }
inline bool in_force_year(const Row& q, std::int64_t y) { return I(q, 5) <= y && (open(q) || I(q, 6) > y); }
inline bool opposed(std::int64_t a, std::int64_t b) { return (a == 0 && b == 2) || (a == 2 && b == 0); }

inline World rows_of(const std::string& path) {
    World x;
    const db::WorldReader r = chrono_test::open_world(path);
    x.w = p508_check::world_of_file(r);
    for (const char* name : {"settlement_census", "artifact", "artifact_kind", "artifact_holding"}) {
        auto rows = r.table_rows(name);
        REQUIRE_MESSAGE(rows.ok(), "cannot read table " << name);
        x.w.t[name] = std::move(rows).value();
    }
    for (const Row& q : x.w.t["settlement_census"]) x.census[I(q, 0)].push_back(&q);
    for (auto& [u, v] : x.census) {
        std::stable_sort(v.begin(), v.end(), [](const Row* a, const Row* b) { return I(*a, 1) < I(*b, 1); });
    }
    for (const Row& q : x.w.t["race"]) x.race[I(q, 0)] = &q;
    for (const Row& q : x.w.t["artifact"]) x.art[I(q, 0)] = &q;
    for (const Row& q : x.w.t["artifact_kind"]) x.akind[I(q, 0)] = &q;
    for (const Row& q : x.w.t["artifact_holding"]) x.hold[I(q, 0)].push_back(&q);
    for (const Row& q : x.w.t["relation"]) x.rel.push_back(&q);
    std::stable_sort(x.rel.begin(), x.rel.end(), [](const Row* a, const Row* b) {
        return std::make_tuple(I(*a, 0), I(*a, 1), I(*a, 2), I(*a, 3), S(*a, 4), I(*a, 5)) <
               std::make_tuple(I(*b, 0), I(*b, 1), I(*b, 2), I(*b, 3), S(*b, 4), I(*b, 5));
    });
    return x;
}

inline const Row* faith_at_event(const World& w, std::int64_t c, std::int64_t x) {
    for (const Row* q : w.rows("faith_of")) {
        if (I(*q, 3) == c && in_force_event(*q, x)) return q;
    }
    return nullptr;
}
inline bool hostile(const World& w, std::int64_t k, std::int64_t o, std::int64_t x) {
    const std::int64_t g = w.faction_god(k);
    if (opposed(w.god_camp(g), w.civ_camp(o))) return true;
    const Row* q = faith_at_event(w, o, x);
    return q != nullptr && opposed(w.god_camp(w.faction_god(I(*q, 1))), w.god_camp(g));
}
inline std::int64_t civ_ending(const World& w, std::int64_t c) {
    const auto it = w.w.civ.find(c);
    return it == w.w.civ.end() ? 0 : I(*it->second, 9);
}
inline std::string rel_at(const Row& q) {
    return "corrupt table 'relation': row (" + n(I(q, 0)) + ", " + n(I(q, 1)) + ", " + n(I(q, 2)) + ", " + n(I(q, 3)) +
           ", " + S(q, 4) + ", " + n(I(q, 5)) + "): ";
}
inline std::string ev_at(std::int64_t e) { return "corrupt table 'event': row " + n(e) + ": "; }
inline bool kept_by(const World& w, std::int64_t a, std::int64_t c, std::int64_t y) {
    const auto it = w.hold.find(a);
    if (it == w.hold.end()) return false;
    for (const Row* h : it->second) {
        if (I(*h, 4) == 1 && I(*h, 6) == c && I(*h, 2) <= y && (null_at(*h, 3) || I(*h, 3) >= y)) return true;
    }
    return false;
}
// P5-11 9 (r4) with a 107 or a 130 opening the faith: the event that opened c's faith whose open temple enshrines a.
inline std::int64_t faith_holding_event(const World& w, std::int64_t a, std::int64_t c, std::int64_t y) {
    const auto ait = w.art.find(a);
    const auto it = w.hold.find(a);
    if (ait == w.art.end() || it == w.hold.end()) return 0;
    for (auto hp = it->second.rbegin(); hp != it->second.rend(); ++hp) {
        const Row& h = **hp;
        if (I(h, 4) != 6 || !(I(h, 2) <= y && (null_at(h, 3) || I(h, 3) >= y))) continue;
        const auto sit = w.w.site.find(I(h, 6));
        if (sit == w.w.site.end()) continue;
        const Row& s = *sit->second;
        if (!(null_at(s, 11) || I(s, 11) >= y)) continue;
        const std::int64_t k = w.one(I(s, 10), "faction");
        if (k == 0 || w.one(I(s, 10), "god") != I(*ait->second, 6)) continue;
        for (const Row* q : w.rows("faith_of")) {
            if (I(*q, 1) == k && I(*q, 3) == c && I(*q, 5) <= y && (open(*q) || I(*q, 6) >= y)) return I(*q, 7);
        }
    }
    return 0;
}

// 12.2 F1 to F10, every message in full, in reading F-T7's order; `first`: only the first.
inline std::vector<std::string> reader_problems(const World& w, bool first = false) {
    std::vector<std::string> out;
    const auto hid = w.rows("hidden_in");
    const auto fo = w.rows("faith_of");
    const auto ci = w.rows("cult_in");
    for (const Row* qp : w.rel) {
        const Row& q = *qp;
        if (S(q, 4) == "hidden_in") {
            const std::int64_t s = I(q, 7);
            if (!(I(q, 0) == FACTION && I(q, 2) == SETTLEMENT && w.key(s) == "cult_hidden" && w.year(s) == I(q, 5) &&
                  w.one(s, "faction") == I(q, 1) && w.one(s, "settlement") == I(q, 3))) {
                out.push_back(rel_at(q) + "hidden_in since_event " + n(s) + " is not a cult_hidden of the pair");
            }
            for (const Row* o : hid) {
                if (o == qp || I(*o, 1) != I(q, 1) || I(*o, 3) != I(q, 3)) continue;
                if (std::make_pair(I(*o, 5), I(*o, 7)) >= std::make_pair(I(q, 5), I(q, 7))) continue;
                if (open(*o) || I(*o, 6) > I(q, 5)) {
                    out.push_back(rel_at(q) + "hidden_in rows overlap for fa" + n(I(q, 1)) + " in s" + n(I(q, 3)) +
                                  " in " + n(I(q, 5)));
                    break;
                }
            }
            const auto f = w.w.faction.find(I(q, 1));
            if (f != w.w.faction.end() && I(*f->second, 12) == ENDED &&
                (open(q) || null_at(*f->second, 9) ||
                 (I(q, 6) > I(*f->second, 9) && I(q, 8) != I(*f->second, 10)))) {   // reading F-T14
                out.push_back(rel_at(q) + "hidden_in of an ended faction fa" + n(I(q, 1)));
            }
        }
        if (S(q, 4) == "faith_of") {   // F6
            const std::int64_t s = I(q, 7), u = I(q, 8);
            bool ok = (w.key(s) == "cult_adopted" || w.key(s) == "faith_changed") && w.one(s, "faction") == I(q, 1) &&
                      w.one(s, "civilization") == I(q, 3);
            if (!open(q)) {
                const auto f = w.w.faction.find(I(q, 1));
                ok = ok && ((w.key(u) == "faith_changed" && w.one(u, "civilization") == I(q, 3) &&
                             w.one(u, "former") == I(q, 1)) ||
                            (u != 0 && u == civ_ending(w, I(q, 3))) ||
                            (f != w.w.faction.end() && u != 0 && u == I(*f->second, 10)));
            }
            if (!ok) {
                out.push_back(rel_at(q) + "faith_of since_event " + n(s) + " or until_event " + n(u) + " does not fit");
            }
        }
        if (first && !out.empty()) return {out[0]};
    }
    for (const auto& [e, ev] : w.w.ev) {
        (void)ev;
        const std::string k = w.key(e);
        if (k == "cult_hidden") {   // F3
            std::int64_t opened = 0;
            for (const Row* q : hid) opened += I(*q, 7) == e ? 1 : 0;
            const auto cs = w.causes(e);
            const bool ok = opened == 1 && cs.size() == 1U && w.key(cs[0]) == "cult_suppressed" &&
                            w.year(cs[0]) == w.year(e) && w.one(cs[0], "faction") == w.one(e, "faction") &&
                            w.one(cs[0], "civilization") == w.one(e, "civilization");
            if (!ok) out.push_back(ev_at(e) + "cult_hidden and its cause disagree");
        }
        if (k == "cult_uncovered") {   // F4
            std::vector<const Row*> closed;
            for (const Row* q : hid) {
                if (I(*q, 8) == e) closed.push_back(q);
            }
            const bool ok = closed.size() == 1U && I(*closed[0], 1) == w.one(e, "faction") &&
                            I(*closed[0], 3) == w.one(e, "settlement") &&
                            w.causes(e) == std::vector<std::int64_t>{I(*closed[0], 7)};
            if (!ok) out.push_back(ev_at(e) + "cult_uncovered does not close its hiding");
        }
        if (k == "faith_changed") {   // F7
            const std::int64_t c = w.one(e, "civilization"), kk = w.one(e, "faction"), F = w.one(e, "former");
            std::vector<const Row*> closes, opens, cin;
            for (const Row* q : fo) {
                if (I(*q, 1) == F && I(*q, 3) == c && I(*q, 8) == e) closes.push_back(q);
                if (I(*q, 1) == kk && I(*q, 3) == c && I(*q, 7) == e) opens.push_back(q);
            }
            for (const Row* q : ci) {
                if (I(*q, 1) == kk && I(*q, 3) == c && in_force_event(*q, e)) cin.push_back(q);
            }
            bool ok = F != kk && closes.size() == 1U && opens.size() == 1U && !cin.empty() &&
                      w.cites(e, I(*cin[0], 7)) && w.cites(e, I(*closes[0], 7));
            if (ok && w.val(e, "overlord") == 1) {
                bool any = false;
                for (const std::int64_t x : w.causes(e)) {
                    any = any || (w.key(x) == "vassal_submitted" && w.one(x, "vassal") == c);
                }
                ok = any;
            }
            if (!ok) out.push_back(ev_at(e) + "faith_changed and its rows disagree");
        }
        if (k == "artifact_corrupted") {   // F8
            const std::int64_t a = w.one(e, "artifact"), c = w.one(e, "civilization"), y = w.year(e);
            if (!kept_by(w, a, c, y)) {
                const std::int64_t fe = faith_holding_event(w, a, c, y);
                if (fe != 0 && !w.cites(e, fe)) {
                    out.push_back(ev_at(e) + "artifact_corrupted: ar" + n(a) + " does not cite its holding and making");
                }
            }
        }
        if (k == "cult_uncovered") {   // F9 (r2)
            const std::int64_t rf = w.val(e, "refuge"), s = w.one(e, "site");
            const auto sit = s != 0 ? w.w.site.find(s) : w.w.site.end();
            const Row* st = sit == w.w.site.end() ? nullptr : sit->second;
            const std::int64_t region = w.w.ev.at(e).region;
            bool ok = false;
            if (rf == fa02api::REFUGE_SCATTERED) {
                ok = s == 0;
            } else if (rf == fa02api::REFUGE_NEW) {
                ok = st != nullptr && I(*st, 2) == SANCTUM && I(*st, 10) == e && I(*st, 3) == region && I(*st, 6) == 0 &&
                     I(*st, 7) == w.one(e, "civilization");
            } else if (rf == fa02api::REFUGE_JOINED) {
                ok = st != nullptr && I(*st, 2) == SANCTUM && I(*st, 3) == region && I(*st, 10) < e &&
                     I(*st, 9) <= w.year(e) && (null_at(*st, 11) || I(*st, 11) > w.year(e)) &&
                     (w.key(I(*st, 10)) == "cult_suppressed" || w.key(I(*st, 10)) == "cult_uncovered") &&
                     w.one(I(*st, 10), "faction") == w.one(e, "faction");
            }
            if (!ok) out.push_back(ev_at(e) + "cult_uncovered e" + n(e) + " and its refuge disagree");
        }
        if (first && !out.empty()) return {out[0]};
    }
    for (const auto& [sid, sp] : w.w.site) {   // F10 (r2)
        const Row& st = *sp;
        if (I(st, 2) != SANCTUM || w.key(I(st, 10)) != "cult_uncovered") continue;
        const auto f = w.w.faction.find(w.one(I(st, 10), "faction"));
        bool ok = false;
        if (f != w.w.faction.end()) {
            const Row& fr = *f->second;
            if (I(fr, 12) == PRESENT || I(fr, 12) == HIDDEN) {
                ok = I(st, 13) == 0 && null_at(st, 11);
            } else {
                ok = I(st, 13) == 7 && I(st, 12) == I(fr, 10) && !null_at(st, 11) && !null_at(fr, 9) &&
                     I(st, 11) == I(fr, 9);
            }
        }
        if (!ok) out.push_back("corrupt table 'site': row " + n(sid) + ": refuge si" + n(sid) + " does not end with its faction");
        if (first && !out.empty()) return {out[0]};
    }
    return out;
}

struct Limits {   // the tuning the invariants read
    std::int64_t spread_step_max = 1, hidden_towns_max = 0, convert_min_years = 0, uncover_min_years = 50,
                 cult_return_years = 0;
};
inline Limits limits_of(const worldgen::data::ContentSet& c) {
    const fa02api::Tuning t = fa02api::tuning_of(c);
    return {t.at("spread_step_max"), t.at("hidden_towns_max"), t.at("convert_min_years"), t.at("uncover_min_years"),
            t.at("cult_return_years")};
}

// 15's invariants that rows show (1 to 7 and 9; 8 is F8), as the reference's `violations`.
inline std::vector<std::string> violations(const World& w, const Limits& t) {
    std::vector<std::string> out;
    const std::int64_t E = w.w.end_year;
    const auto hid = w.rows("hidden_in");
    const auto ci = w.rows("cult_in");
    const auto fo = w.rows("faith_of");
    // 1
    for (const Row* q : hid) {
        const std::int64_t k = I(*q, 1), u = I(*q, 3), y1 = open(*q) ? E + 1 : I(*q, 6);
        std::vector<const Row*> rs = ci;
        rs.insert(rs.end(), fo.begin(), fo.end());
        for (const Row* r : rs) {
            if (I(*r, 1) != k) continue;
            const std::int64_t lo = std::max(I(*q, 5), I(*r, 5)), hi = std::min(y1, open(*r) ? E + 1 : I(*r, 6));
            if (lo >= hi) continue;
            if (I(*r, 7) < I(*q, 7) && w.owner_at(u, I(*q, 5)) == I(*r, 3)) continue;
            if (I(*q, 8) == I(*r, 7) && I(*r, 5) == lo) continue;   // reading F-T15
            std::set<std::int64_t> ys = {lo};
            if (const auto it = w.census.find(u); it != w.census.end()) {
                for (const Row* c : it->second) {
                    if (I(*c, 1) >= lo && I(*c, 1) < hi) ys.insert(I(*c, 1));
                }
            }
            for (const std::int64_t y : ys) {
                // integration L-F3: a row closed in the step of its closing event is dated at that step's bookkeeping
                // (P3-04); from the closing event's year on it is read as ended (in force by event ids, as F-T13).
                if (!open(*q) && y >= w.year(I(*q, 8))) continue;
                // P6-02 round two (reading T-R13 of fa_02_faiths_reference.py): taken by r's realm in y after the
                // pantheon's pass; the next step closes the row (by rule 1 when the town fell that year)
                if (!open(*q) && I(*q, 6) == y + 1 && w.owner_at(u, y - 1) != I(*r, 3)) continue;
                if (w.owner_at(u, y) == I(*r, 3)) {
                    out.push_back("1: fa" + n(k) + " hidden in s" + n(u) + " while c" + n(I(*r, 3)) + " holds it openly (" +
                                  S(*r, 4) + ") in " + n(y));
                    break;
                }
            }
        }
    }
    // 2
    for (const Row* q : fo) {
        const std::int64_t k = I(*q, 1), c = I(*q, 3);
        bool covered = false;
        for (const Row* r : ci) {
            covered = covered || (I(*r, 1) == k && I(*r, 3) == c && I(*r, 5) <= I(*q, 5) &&
                                  (open(*r) || (!open(*q) && I(*r, 6) >= I(*q, 6))));
        }
        if (!covered) out.push_back("2: faith_of fa" + n(k) + " c" + n(c) + " since " + n(I(*q, 5)) + " without its cult_in");
    }
    std::map<std::int64_t, std::vector<const Row*>> by_civ;
    for (const Row* q : fo) by_civ[I(*q, 3)].push_back(q);
    for (auto& [c, rs] : by_civ) {
        std::stable_sort(rs.begin(), rs.end(), [](const Row* a, const Row* b) {
            return std::make_pair(I(*a, 5), I(*a, 7)) < std::make_pair(I(*b, 5), I(*b, 7));
        });
        for (std::size_t i = 1; i < rs.size(); ++i) {
            if (open(*rs[i - 1]) || I(*rs[i - 1], 6) > I(*rs[i], 5)) out.push_back("2: two faiths of c" + n(c) + " in " + n(I(*rs[i], 5)));
            if (w.key(I(*rs[i], 7)) == "faith_changed" && I(*rs[i], 5) - I(*rs[i - 1], 5) < t.convert_min_years) {
                out.push_back("4: c" + n(c) + " changed its faith after " + n(I(*rs[i], 5) - I(*rs[i - 1], 5)) + " years (e" +
                              n(I(*rs[i], 7)) + ")");
            }
        }
    }
    // 3
    std::map<std::int64_t, std::int64_t> per_e;
    for (const std::int64_t e2 : w.of("cult_hidden")) {
        const auto cs = w.causes(e2);
        const std::int64_t e = cs.empty() ? 0 : cs[0];
        ++per_e[e];
        const std::int64_t k = w.one(e2, "faction"), c = w.one(e2, "civilization"), u = w.one(e2, "settlement");
        if (w.key(e) != "cult_suppressed" || w.year(e) != w.year(e2)) {
            out.push_back("3: e" + n(e2) + " is not in the step of its suppression");
            continue;
        }
        if (!w.owned_in(u, w.year(e2), c)) out.push_back("3: e" + n(e2) + ": s" + n(u) + " is not c" + n(c) + "'s");
        for (const Row* o : hid) {
            if (I(*o, 1) == k && I(*o, 3) == u && I(*o, 7) != e2 && in_force_event(*o, e2)) {
                out.push_back("3: e" + n(e2) + ": s" + n(u) + " already hidden for fa" + n(k));
            }
        }
        const auto f = w.w.faction.find(k);
        if (f != w.w.faction.end() && I(*f->second, 12) == ENDED && I(*f->second, 10) == e) {
            out.push_back("3: e" + n(e2) + ": fa" + n(k) + " ended with e" + n(e));
        }
    }
    for (const auto& [e, cnt] : per_e) {
        if (cnt > t.hidden_towns_max) out.push_back("3: e" + n(e) + " drove fa" + n(w.one(e, "faction")) + " under in " + n(cnt) + " towns");
    }
    // 4
    std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t> seen;
    std::vector<std::int64_t> moves = w.of("cult_adopted");
    for (const std::int64_t e : w.of("faith_changed")) moves.push_back(e);
    std::sort(moves.begin(), moves.end());
    for (const std::int64_t e : moves) {
        const auto key = std::make_pair(w.one(e, "civilization"), w.year(e));
        if (seen.count(key) != 0U) out.push_back("4: c" + n(key.first) + " took two faiths in " + n(key.second));
        seen[key] = e;
    }
    for (const std::int64_t e : w.of("faith_changed")) {
        if (w.one(e, "former") == w.one(e, "faction")) out.push_back("4: e" + n(e) + " changes to its own faith");
        if (!w.owned_in(w.w.ev.at(e).settlement, w.year(e), w.one(e, "civilization"))) {
            out.push_back("4: e" + n(e) + " not in a settlement of c" + n(w.one(e, "civilization")));
        }
    }
    // 5
    std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t> per;
    const auto supp = w.of("cult_suppressed");
    for (const std::int64_t e : w.of("cult_spread")) {
        const std::int64_t k = w.one(e, "faction"), a = w.one(e, "civilization"), fr = w.one(e, "from"), y = w.year(e);
        ++per[{k, y}];
        bool had = false;
        for (const Row* q : ci) had = had || (I(*q, 1) == k && I(*q, 3) == fr && I(*q, 5) < y && in_force_event(*q, e));
        if (!had) out.push_back("5: e" + n(e) + ": c" + n(fr) + " held no fa" + n(k) + " at the step's start");
        bool linked = false;
        for (const Row* q : w.rel) {
            const std::string kind = S(*q, 4);
            if ((kind == "alliance" || kind == "trade") && I(*q, 1) == std::min(a, fr) && I(*q, 3) == std::max(a, fr) &&
                in_force_event(*q, e)) {
                linked = true;
            }
            if (kind == "vassal" && ((I(*q, 1) == a && I(*q, 3) == fr) || (I(*q, 1) == fr && I(*q, 3) == a)) &&
                in_force_event(*q, e)) {
                linked = true;
            }
        }
        if (!linked) out.push_back("5: e" + n(e) + ": no link between c" + n(fr) + " and c" + n(a));
        for (const std::int64_t s : supp) {
            if (s < e && w.one(s, "faction") == k && w.one(s, "civilization") == a && y - t.cult_return_years < w.year(s) &&
                w.year(s) <= y) {
                out.push_back("5: e" + n(e) + ": fa" + n(k) + " back in c" + n(a) + " within cult_return_years of e" + n(s));
            }
        }
    }
    for (const auto& [ky, cnt] : per) {
        if (cnt > t.spread_step_max) out.push_back("5: fa" + n(ky.first) + " spread " + n(cnt) + " times in " + n(ky.second));
    }
    // 6
    for (const std::int64_t e : w.of("cult_uncovered")) {
        const std::int64_t k = w.one(e, "faction"), o = w.one(e, "civilization"), u = w.one(e, "settlement");
        std::vector<const Row*> rows;
        for (const Row* q : hid) {
            if (I(*q, 8) == e) rows.push_back(q);
        }
        if (rows.size() != 1U || w.causes(e) != std::vector<std::int64_t>{I(*rows[0], 7)}) {
            out.push_back("6: e" + n(e) + " does not close its row");
            continue;
        }
        if (w.year(e) - I(*rows[0], 5) < t.uncover_min_years) out.push_back("6: e" + n(e) + ": the hiding is too young");
        if (!w.owned_in(u, w.year(e), o)) out.push_back("6: e" + n(e) + ": c" + n(o) + " does not hold s" + n(u));
        if (!hostile(w, k, o, e)) out.push_back("6: e" + n(e) + ": c" + n(o) + " is not hostile to fa" + n(k));
    }
    // 7
    for (const Row* q : hid) {
        const std::int64_t k = I(*q, 1), u = I(*q, 3);
        const auto f = w.w.faction.find(k);
        if (f != w.w.faction.end() && I(*f->second, 12) == ENDED &&
            (open(*q) || (I(*q, 6) > I(*f->second, 9) && I(*q, 8) != I(*f->second, 10)))) {
            out.push_back("7: hidden_in fa" + n(k) + " s" + n(u) + " outlives its following");
        }
        if (open(*q) || w.key(I(*q, 8)) == "cult_uncovered") continue;
        const std::int64_t x = I(*q, 8);
        const auto st = w.w.stl.find(u);
        bool ok = (st != w.w.stl.end() && I(*st->second, 13) == x) ||
                  (f != w.w.faction.end() && I(*f->second, 10) == x);
        if (!ok) {
            const std::int64_t o = w.owner_at(u, I(*q, 6));
            for (const Row* r : ci) {
                ok = ok || (I(*r, 1) == k && I(*r, 3) == o && I(*r, 7) <= x && (I(*r, 8) == 0 || I(*r, 8) > x));
            }
        }
        if (!ok) out.push_back("7: hidden_in fa" + n(k) + " s" + n(u) + " closed by e" + n(x) + ", which is no ending of 7.1");
    }
    // 9
    for (const auto& [a, ap] : w.art) {
        const Row& art = *ap;
        if (w.key(I(art, 11)) != "faith_changed") continue;
        const auto kd = w.akind.find(I(art, 2));
        if (kd == w.akind.end() || I(*kd->second, 4) != 4 || w.god_camp(I(art, 6)) != 2) {
            out.push_back("9: ar" + n(a) + " is not a relic of an evil god");
        }
        const auto hs = w.hold.find(a);
        if (hs == w.hold.end() || hs->second.empty()) continue;
        const Row& h = *hs->second.front();
        const std::int64_t s = w.one(I(art, 11), "site");
        if (s != 0 ? !(I(h, 4) == 6 && I(h, 6) == s) : !(I(h, 4) == 1 && I(h, 6) == w.one(I(art, 11), "civilization"))) {
            out.push_back("9: ar" + n(a) + " has the wrong first holding");
        }
    }
    return out;
}

inline std::vector<std::pair<std::string, std::int64_t>> stats(const World& w) {
    std::vector<std::pair<std::string, std::int64_t>> out;
    const auto fo = w.rows("faith_of");
    const auto ch = w.of("faith_changed");
    std::int64_t ov = 0;
    for (const std::int64_t e : ch) ov += w.val(e, "overlord") == 1 ? 1 : 0;
    out.emplace_back("faiths_changed", static_cast<std::int64_t>(ch.size()));
    out.emplace_back("faiths_changed_overlord", ov);
    std::int64_t adopted_ov = 0;
    for (const std::int64_t e : w.of("cult_adopted")) {
        // F-T9 (lead ruling, P6-02 tests round three): FA-02 13.1 item 8's "at its year": rows in force at the
        // 107's year (since <= Y < until), as the reference
        const std::int64_t c = w.one(e, "civilization"), k = w.one(e, "faction"), y = w.year(e);
        for (const Row* q : w.rows("vassal")) {
            if (I(*q, 1) != c || !in_force_year(*q, y)) continue;
            bool f = false;
            for (const Row* r : fo) f = f || (I(*r, 1) == k && I(*r, 3) == I(*q, 3) && in_force_year(*r, y));
            if (f) {
                ++adopted_ov;
                break;
            }
        }
    }
    out.emplace_back("faiths_adopted_overlord", adopted_ov);
    std::int64_t vl = 0;
    std::map<std::int64_t, std::int64_t> per;
    for (const std::int64_t e : w.of("cult_spread")) {
        bool b = false;
        for (const std::int64_t x : w.causes(e)) b = b || w.key(x) == "vassal_submitted";
        vl += b ? 1 : 0;
        ++per[w.one(e, "faction")];
    }
    std::int64_t mx = 0;
    for (const auto& [k, c] : per) mx = std::max(mx, c);
    out.emplace_back("spreads_by_vassal_link", vl);
    out.emplace_back("spreads_max_per_faith", mx);
    std::set<std::int64_t> supp;
    for (const std::int64_t e : w.of("cult_hidden")) {
        for (const std::int64_t x : w.causes(e)) {
            if (w.key(x) == "cult_suppressed") supp.insert(x);
        }
    }
    out.emplace_back("cults_gone_under", static_cast<std::int64_t>(w.of("cult_hidden").size()));
    out.emplace_back("suppressions_gone_under", static_cast<std::int64_t>(supp.size()));
    const auto unc = w.of("cult_uncovered");
    out.emplace_back("cults_uncovered", static_cast<std::int64_t>(unc.size()));
    std::int64_t hopen = 0;
    for (const Row* q : w.rows("hidden_in")) hopen += open(*q) ? 1 : 0;
    out.emplace_back("hidden_presences_at_end", hopen);
    std::set<std::int64_t> rel, realms;
    for (const Row* q : fo) {
        if (open(*q)) {
            rel.insert(I(*q, 1));
            realms.insert(I(*q, 3));
        }
    }
    out.emplace_back("religions_at_end", static_cast<std::int64_t>(rel.size()));
    out.emplace_back("realms_with_faith_at_end", static_cast<std::int64_t>(realms.size()));
    for (const auto& [key, code] : std::vector<std::pair<std::string, std::int64_t>>{
             {"uncovered_refuges", 1}, {"uncovered_joined", 2}, {"uncovered_scattered", 0}}) {
        std::int64_t c = 0;
        for (const std::int64_t e : unc) c += w.val(e, "refuge") == code ? 1 : 0;
        out.emplace_back(key, c);
    }
    std::int64_t ref = 0;
    for (const auto& [sid, sp] : w.w.site) {
        ref += I(*sp, 2) == SANCTUM && w.key(I(*sp, 10)) == "cult_uncovered" && null_at(*sp, 11) ? 1 : 0;
    }
    out.emplace_back("refuges_at_end", ref);
    return out;
}

// 13.2's reads on rows (the reference's), for the Timeline cases.
inline std::vector<std::int64_t> hidden_at(const World& w, std::int64_t u, std::int64_t y) {
    std::vector<std::int64_t> out;
    for (const Row* q : w.rows("hidden_in")) {
        if (I(*q, 3) == u && in_force_year(*q, y)) out.push_back(I(*q, 1));
    }
    std::sort(out.begin(), out.end());
    return out;
}
inline std::vector<std::int64_t> hidden_places_at(const World& w, std::int64_t k, std::int64_t y) {
    std::vector<std::int64_t> out;
    for (const Row* q : w.rows("hidden_in")) {
        if (I(*q, 1) == k && in_force_year(*q, y)) out.push_back(I(*q, 3));
    }
    std::sort(out.begin(), out.end());
    return out;
}
inline std::int64_t worship_at(const World& w, std::int64_t k, std::int64_t c, std::int64_t y) {
    for (const Row* q : w.rows("faith_of")) {
        if (I(*q, 1) == k && I(*q, 3) == c && in_force_year(*q, y)) return 2;
    }
    for (const Row* q : w.rows("cult_in")) {
        if (I(*q, 1) == k && I(*q, 3) == c && in_force_year(*q, y)) return 1;
    }
    return 0;
}
inline std::int64_t following_word_at(const World& w, std::int64_t k, std::int64_t y) {
    const auto f = w.w.faction.find(k);
    if (f == w.w.faction.end() || y < I(*f->second, 7)) return 0;
    if (I(*f->second, 2) != 1) return 0;   // FA-03 13.2: a guild (kind 2) is no following
    if (I(*f->second, 12) == ENDED && !null_at(*f->second, 9) && y >= I(*f->second, 9)) return 4;
    for (const Row* q : w.rows("faith_of")) {
        if (I(*q, 1) == k && in_force_year(*q, y)) return 1;
    }
    if (I(*f->second, 12) == HIDDEN) {
        for (const auto& [sid, sp] : w.w.site) {
            if (I(*sp, 2) == SANCTUM && w.key(I(*sp, 10)) == "cult_suppressed" && w.one(I(*sp, 10), "faction") == k &&
                y >= I(*sp, 9)) {
                return 3;
            }
        }
    }
    return 2;
}

}  // namespace fa02_check
