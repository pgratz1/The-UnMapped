#pragma once

// FA-03a (docs/specs/fa-03a-guild-followups.md r1): the C++ port of fa_03_guilds_reference.py's 0.38.0 parts.
//   - fa03a_f: the formulas and decisions of 1.1 to 1.6, 3.1, 3.2, 4.2 and G13 on values, and vectors() whose lines
//     hash to worldgen/tests/golden/fa-03a-guilds.txt (written by the reference's golden-038; never C++ output);
//   - fa03a_check: the invariants of 6 that rows show (items 3, 5, 6, 7, 8 in their row parts; readings R-T5, R-T6 of
//     docs/reviews/fa-03a-tests-notes.md), with the reference's violations_038 texts.
// G10 and G11 as amended and G13 are in fa_03_checks.hpp's reader_problems (taken when the world's catalogue is
// 0.38.0's); so are the 0.38.0 branches of FA-03's invariants, draw checks and stats.

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "fa_03_checks.hpp"
#include "fa_03a_api.hpp"

namespace fa03a_f {

using fa03_f::d;
using fa03_f::j;
using fa03_f::js;
using fa03_f::NONE_L;
using fa03_f::ONE;
using fa03_f::U;
inline constexpr std::uint64_t VEC_SEED = 42;

inline std::string Ls(std::int64_t L) { return L == NONE_L ? "-" : d(L); }
inline std::string w_(const std::vector<std::string>& xs) { return js(xs, ","); }

// 1.2
inline fa03_f::RecordYear record_year_of(std::uint64_t seed, std::int64_t s, std::int64_t E, std::int64_t o,
                                         std::int64_t la, std::int64_t span, std::int64_t margin) {
    const auto [yo, yl] = fa03_f::windows(E, o, la);
    return fa03_f::record_year(yo, yl, span, margin, fa03_f::D(seed, "hist.guilds.record_year", yo, s, 0, 0));
}

// 1.1 on a hand-made log
struct LogEvent {
    std::int64_t id = 0, year = 0;
    std::string key;
    std::vector<std::pair<std::string, std::int64_t>> parts;   // (role, civilization)
};
inline std::set<std::int64_t> classes_of(const std::vector<std::string>& words) {
    std::set<std::int64_t> out;
    const auto& ws = fa03_f::occ_words();
    for (const std::string& x : words) {
        const auto it = std::find(ws.begin(), ws.end(), x);
        if (it != ws.end()) out.insert(static_cast<std::int64_t>(it - ws.begin()) + 1);
    }
    return out;
}
inline std::pair<std::int64_t, std::int64_t> occasion_search(const std::vector<LogEvent>& log, std::int64_t c,
                                                             std::int64_t Y, std::int64_t years,
                                                             const std::vector<std::string>& words) {
    const std::set<std::int64_t> cl = classes_of(words);
    if (years == 0 || cl.empty()) return {0, 0};
    std::pair<std::int64_t, std::int64_t> best{0, 0};
    for (const LogEvent& e : log) {
        if (e.year < Y - years || e.year > Y) continue;
        const fa03_f::OccKind* k = fa03_f::occ_kind(e.key);
        if (k == nullptr || cl.count(k->cls) == 0U) continue;
        bool names = false;
        for (const auto& [r, x] : e.parts) {
            names = names || (x == c && std::find(k->roles.begin(), k->roles.end(), r) != k->roles.end());
        }
        if (names) best = {k->cls, e.id};
    }
    return best;
}
inline const std::vector<LogEvent>& vec_log() {
    static const std::vector<LogEvent> v = {
        {1, 100, "peace", {{"winner", 1}, {"loser", 2}}},
        {2, 150, "truce", {{"parties", 2}, {"parties", 3}}},
        {3, 200, "sacked", {{"attacker", 3}, {"defender", 1}}},
        {4, 200, "plague_outbreak", {{"civilization", 1}}},
        {5, 250, "monster_raid", {{"civilization", 2}}},
        {6, 260, "trade_opened", {{"partner_a", 1}, {"partner_b", 3}}},
        {7, 300, "artifact_corrupted", {{"civilization", 3}}},
        {8, 300, "succession_disputed", {{"civilization", 1}}},
        {9, 310, "cult_suppressed", {{"civilization", 2}}},
        {10, 320, "war_declared", {{"attacker", 1}, {"defender", 2}}},
        {11, 320, "famine", {{"civilization", 2}}},
        {12, 330, "divine_monster", {{"civilization", 3}}},
        {13, 330, "tyranny", {{"civilization", 1}}},
        {14, 340, "settlement_captured", {{"attacker", 2}, {"defender", 3}}},
        {15, 340, "war_won", {{"winner", 3}, {"loser", 1}}},
        {16, 350, "settlement_overrun", {{"civilization", 1}}},
        {17, 360, "monster_raid", {{"monster", 1}}},
        {18, 360, "succession_disputed", {{"claimant", 2}}}};
    return v;
}

// 1.3, 1.5: lists of (u, pop)
using UP = std::vector<std::pair<std::int64_t, std::int64_t>>;
inline std::int64_t most_populous(const UP& us) {
    if (us.empty()) return 0;
    return std::min_element(us.begin(), us.end(), [](const auto& a, const auto& b) {
               return std::make_pair(-a.second, a.first) < std::make_pair(-b.second, b.first);
           })->first;
}
inline std::int64_t return_town(const UP& named, std::int64_t cap, const UP& towns) {
    if (const std::int64_t u = most_populous(named); u != 0) return u;
    if (cap != 0) return cap;
    return most_populous(towns);
}
inline std::int64_t house_choice(const UP& S, const std::set<std::int64_t>& hold) {
    UP free;
    for (const auto& x : S) {
        if (hold.count(x.first) == 0U) free.push_back(x);
    }
    if (const std::int64_t u = most_populous(free); u != 0) return u;
    return most_populous(S);
}

// 1.6 item 2
inline bool has_of_word(const std::string& name) {
    std::size_t i = 0;
    while (i <= name.size()) {
        const std::size_t sp = name.find(' ', i);
        const std::string run = name.substr(i, sp == std::string::npos ? std::string::npos : sp - i);
        std::string letters;
        for (const char ch : run) {
            if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')) {
                letters += static_cast<char>(ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch);
            }
        }
        if (letters == "of") return true;
        if (sp == std::string::npos) break;
        i = sp + 1;
    }
    return false;
}
inline std::string joiner(const std::string& name) { return has_of_word(name) ? " at " : " of "; }

// 3.1: the 0.38.0 tuning (fields in data order) and its messages
struct Field038 {
    std::string name;
    bool record = false;
    std::int64_t lo = 0, hi = 0;
    std::vector<std::int64_t> shipped, code_default;
};
inline const std::vector<Field038>& fields_038() {
    static const std::vector<Field038> v = [] {
        std::vector<Field038> out;
        for (const fa03api::Field& f : fa03api::fields()) {
            if (f.name == "drive_permille") continue;
            Field038 x{f.name, f.record, f.lo, f.hi, f.shipped, f.code_default};
            if (f.name == "drive_motive_permille") {
                const auto& m = fa03aapi::shipped_motives();
                x.shipped = {m[0], m[1], m[2]};
            }
            out.push_back(x);
        }
        for (const fa03aapi::NewField& f : fa03aapi::new_fields()) {
            out.push_back(Field038{f.name, false, f.lo, f.hi, {f.shipped}, {f.code_default}});
        }
        return out;
    }();
    return v;
}
struct Tuning038 {
    std::map<std::string, std::int64_t> i;
    std::map<std::string, std::vector<std::pair<std::string, std::int64_t>>> r;
};
inline Tuning038 shipped_038() {
    Tuning038 t;
    for (const Field038& f : fields_038()) {
        if (!f.record) {
            t.i[f.name] = f.shipped[0];
            continue;
        }
        for (std::size_t k = 0; k < 3U; ++k) t.r[f.name].emplace_back(fa03api::motive_keys()[k], f.shipped[k]);
    }
    return t;
}
inline std::vector<std::string> tuning_messages(const Tuning038& t) {
    if (t.i.count("drive_permille") != 0U) return {fa03aapi::DRIVE_PERMILLE_REFUSED};
    std::vector<std::string> out;
    for (const Field038& f : fields_038()) {
        if (f.record) {
            const auto it = t.r.find(f.name);
            std::vector<std::pair<std::string, std::int64_t>> v;
            if (it == t.r.end()) {
                for (std::size_t k = 0; k < 3U; ++k) v.emplace_back(fa03api::motive_keys()[k], f.code_default[k]);
            } else {
                v = it->second;
            }
            bool shape = v.size() == 3U;
            for (std::size_t k = 0; shape && k < 3U; ++k) shape = v[k].first == fa03api::motive_keys()[k];
            if (!shape) {
                out.push_back(f.name + " is not a motive record");
                continue;
            }
            for (const auto& [k, x] : v) {
                if (x < f.lo || x > f.hi) out.push_back(f.name + "." + k + " " + d(x) + " outside [" + d(f.lo) + ", " + d(f.hi) + "]");
            }
            continue;
        }
        const auto it = t.i.find(f.name);
        const std::int64_t x = it == t.i.end() ? f.code_default[0] : it->second;
        if (x < f.lo || x > f.hi) out.push_back(f.name + " " + d(x) + " outside [" + d(f.lo) + ", " + d(f.hi) + "]");
    }
    if (!out.empty()) return out;
    const auto g = [&](const char* k) { const auto it = t.i.find(k); return it == t.i.end() ? std::int64_t{0} : it->second; };
    if (g("spread_permille") < g("word_permille")) {
        out.push_back("spread_permille " + d(g("spread_permille")) + " is below word_permille " + d(g("word_permille")));
    }
    return out;
}

// 3.2: the data checks (FA-03 10.2's, then guild_occasion, the duplicate of reading R-T3, guild_form_emblem)
struct DefIn {
    std::int64_t order = 0;
    std::string key, side;
    std::int64_t open_permille = 0, late_permille = 0;
    std::vector<std::string> founders, forms, house_forms, occasions;
};
inline std::vector<DefIn> defs_in_038() {
    std::vector<DefIn> out;
    for (const fa03aapi::GuildDef038& g : fa03aapi::guild_defs_038()) {
        const fa03api::GuildDef& b = fa03api::guild_defs().at(static_cast<std::size_t>(g.order - 1));
        out.push_back(DefIn{g.order, g.key, b.side, g.open_permille, g.late_permille, g.founders, g.forms, g.house_forms,
                            g.occasions});
    }
    return out;
}
using CultureForms = std::map<std::string, std::map<std::string, std::vector<std::string>>>;
inline std::vector<std::string> data_messages(std::vector<DefIn> defs, const CultureForms& cf) {
    std::vector<std::string> out;
    std::vector<std::int64_t> orders;
    std::vector<std::string> sides;
    for (const DefIn& x : defs) {
        orders.push_back(x.order);
        sides.push_back(x.side);
    }
    std::sort(orders.begin(), orders.end());
    std::sort(sides.begin(), sides.end());
    if (orders != std::vector<std::int64_t>{1, 2, 3, 4, 5, 6}) out.emplace_back("guild definitions are not six with order 1 to 6");
    if (sides != std::vector<std::string>{"both", "both", "bright", "bright", "dark", "dark"}) {
        out.emplace_back("guild sides are not two bright, two dark and two both");
    }
    std::sort(defs.begin(), defs.end(), [](const DefIn& a, const DefIn& b) { return a.key < b.key; });
    for (const DefIn& x : defs) {
        if (!(x.open_permille < x.late_permille)) {
            out.push_back("guild " + x.key + " open_permille " + d(x.open_permille) + " is not below late_permille " + d(x.late_permille));
        }
        for (const std::string& w : x.founders) {
            const auto& fk = fa03api::fit_keys();
            if (std::find(fk.begin(), fk.begin() + 8, w) == fk.begin() + 8) out.push_back("guild " + x.key + " founder " + w + " is unknown");
        }
    }
    const auto& ow = fa03_f::occ_words();
    for (const DefIn& x : defs) {
        for (const std::string& o : x.occasions) {
            if (std::find(ow.begin(), ow.end(), o) == ow.end()) out.push_back("guild " + x.key + " occasion " + o + " is unknown");
        }
        std::set<std::string> rep;
        for (const std::string& o : x.occasions) {
            if (std::count(x.occasions.begin(), x.occasions.end(), o) > 1 && std::find(ow.begin(), ow.end(), o) != ow.end()) rep.insert(o);
        }
        for (const std::string& o : rep) out.push_back("guild " + x.key + " occasion " + o + " is repeated");
        std::vector<std::string> fs = x.forms;
        fs.insert(fs.end(), x.house_forms.begin(), x.house_forms.end());
        for (const std::string& f : fs) {
            if (f.find("{emblem}") == std::string::npos) out.push_back("guild " + x.key + " form \"" + f + "\" has no {emblem}");
        }
    }
    for (const auto& [ck, m] : cf) {
        for (const auto& [gk, fs] : m) {
            (void)gk;
            for (const std::string& f : fs) {
                if (f.find("{emblem}") == std::string::npos) out.push_back("culture " + ck + " guild form \"" + f + "\" has no {emblem}");
            }
        }
    }
    return out;
}

inline std::map<std::string, std::vector<std::string>> vectors() {
    std::map<std::string, std::vector<std::string>> v;
    for (const fa03aapi::GuildDef038& g : fa03aapi::guild_defs_038()) {
        for (const std::int64_t E : {2000, 6000, 10000, 12000}) {
            for (const auto& [sp, mg] : std::vector<std::pair<std::int64_t, std::int64_t>>{
                     {0, 0}, {300, 50}, {1000, 0}, {150, 30}, {500, 100}, {300, 1000}, {1000, 1000}, {0, 1000}}) {
                const auto [yo, yl] = fa03_f::windows(E, g.open_permille, g.late_permille);
                const auto r = record_year_of(VEC_SEED, g.order, E, g.open_permille, g.late_permille, sp, mg);
                v["record_year"].push_back(d(g.order) + " " + d(E) + " " + d(sp) + " " + d(mg) + " -> " + d(yo) + " " +
                                           d(yl) + " " + d(r.to) + " " + d(r.from) + " " + d(r.rec));
            }
        }
    }
    for (const fa03_f::OccKind& k : fa03_f::occ_kinds()) {
        v["occasion_kinds"].push_back(k.key + " " + d(k.id) + " -> " + d(k.cls) + " " + w_(k.roles));
    }
    const auto& defs = fa03aapi::guild_defs_038();
    const std::vector<std::vector<std::string>> words = {fa03_f::occ_words(), defs[0].occasions, defs[3].occasions,
                                                         defs[5].occasions, {}, {"trade"}, {"monsters", "throne_disputed"}};
    for (const auto& ws : words) {
        for (std::int64_t c = 1; c <= 4; ++c) {
            for (const std::int64_t Y : {99, 200, 300, 340, 360}) {
                for (const std::int64_t ny : {0, 10, 40, 100, 300}) {
                    const auto [o, e] = occasion_search(vec_log(), c, Y, ny, ws);
                    v["occasion_search"].push_back(w_(ws) + " " + d(c) + " " + d(Y) + " " + d(ny) + " -> " + d(o) + " " + d(e));
                }
            }
        }
    }
    for (std::int64_t fit = 0; fit < 9; ++fit) {
        for (std::int64_t s = 1; s <= 6; ++s) {
            for (std::int64_t side = 0; side < 3; ++side) {
                v["band"].push_back(d(fit) + " " + d(s) + " " + d(side) + " -> " + d(fa03_f::band_of(fit, s, side)));
            }
        }
    }
    for (const std::int64_t p : {0, 1, 30, 1000, 300000, 1000000}) {
        for (const std::int64_t f : {0, 30, 600, 1000, 2000, 4000}) {
            for (const std::int64_t L : {NONE_L, std::int64_t{1}, std::int64_t{9}, std::int64_t{400}}) {
                v["drive_ppm"].push_back(d(p) + " " + d(f) + " " + Ls(L) + " -> " + d(fa03_f::drive_ppm_p(p, f, L)));
            }
        }
    }
    for (const std::int64_t p : {0, 1, 30, 600, 2000, 999999, 1000000}) {
        const std::int64_t th = std::min(ONE, p * ONE / 1000000);
        std::set<U> us = {static_cast<U>(std::max<std::int64_t>(0, th - 1)) << 32U, 0};
        if (th < ONE) {
            us.insert(static_cast<U>(th) << 32U);
            us.insert((static_cast<U>(th) << 32U) | 0xFFFFFFFFULL);
        }
        for (const U u : us) v["chance_ppm"].push_back(d(p) + " " + std::to_string(u) + " -> " + d(fa03_f::chance_ppm(u, p) ? 1 : 0));
    }
    const auto ups = [](const UP& xs) {
        std::vector<std::string> o;
        for (const auto& [u, p] : xs) o.push_back(d(u) + ":" + d(p));
        return js(o);
    };
    struct RT {
        UP named;
        std::int64_t cap = 0;
        UP towns;
    };
    for (const RT& r : std::vector<RT>{{{{5, 100}, {7, 300}}, 9, {{9, 900}}}, {{{5, 300}, {3, 300}}, 9, {}},
                                        {{}, 9, {{4, 50}}}, {{}, 0, {{4, 50}, {2, 50}, {8, 70}}}, {{}, 0, {}},
                                        {{{6, 0}}, 0, {{1, 9}}}}) {
        v["return_town"].push_back(ups(r.named) + " | " + d(r.cap) + " | " + ups(r.towns) + " -> " +
                                   d(return_town(r.named, r.cap, r.towns)));
    }
    for (const auto& [S, hold] : std::vector<std::pair<UP, std::set<std::int64_t>>>{
             {{{1, 500}, {2, 900}, {3, 800}}, {2}}, {{{1, 500}, {2, 900}}, {1, 2}}, {{}, {}}, {{{4, 10}, {5, 10}}, {4}},
             {{{4, 10}, {5, 10}}, {}}, {{{7, 1}}, {7}}}) {
        v["house_choice"].push_back(ups(S) + " | " + j(std::vector<std::int64_t>(hold.begin(), hold.end())) + " -> " + d(house_choice(S, hold)));
    }
    const auto us_ = [](std::string s) {
        std::replace(s.begin(), s.end(), ' ', '_');
        return s;
    };
    for (const char* n : {"The Hall of the Golden Helm", "The Golden Helm Hall", "The Ofrin Band", "The of",
                          "The Hand-of the Velvet", "The OF Circle", "The Coven of-the Moon", "The Black Lily", "Of Moon",
                          "The Den of'the Moon"}) {
        const std::string s(n);
        v["joiner"].push_back(us_(s) + " -> " + d(has_of_word(s) ? 1 : 0) + " " + us_(s + joiner(s) + "Nourd Deep"));
    }
    for (const std::int64_t fit : {0, 1, 8}) {
        for (const std::int64_t s : {1, 3, 6}) {
            for (std::int64_t side = 0; side < 3; ++side) {
                for (const auto& [o, cls] : std::vector<std::pair<std::int64_t, std::vector<std::int64_t>>>{
                         {0, {}}, {0, {2}}, {1, {1}}, {1, {1, 1}}, {1, {2}}, {3, {1, 3}}, {8, {}}}) {
                    const std::int64_t b = fa03_f::band_of(fit, s, side);
                    for (const std::int64_t bb : {b, b + 1}) {
                        v["g13"].push_back(d(fit) + " " + d(s) + " " + d(side) + " " + d(o) + " " + d(bb) + " " + j(cls) +
                                           " -> " + d(fa03_f::g13_ok(o, bb, fit, s, side, cls) ? 1 : 0));
                    }
                }
            }
        }
    }
    struct PC {
        std::int64_t n132 = 0, n134 = 0, n133 = 0;
        std::vector<std::int64_t> mv;
    };
    for (const PC& pc : std::vector<PC>{{6, 0, 0, {0, 0, 0, 0, 0, 0}}, {6, 3, 2, {1, 0, 1, 0, 0, 0}},
                                        {6, 5, 4, {1, 1, 1, 1, 1, 1}}, {6, 0, 0, {1, 1, 1, 1, 1, 1}},
                                        {6, 2, 0, {0, 0, 0, 0, 0, 1}}}) {
        const std::int64_t n132 = pc.n132, n134 = pc.n134, n133 = pc.n133;
        const std::vector<std::int64_t>& mv = pc.mv;
        std::vector<std::string> walk;
        for (std::int64_t i = 0; i < n132; ++i) walk.push_back("f" + d(i));
        for (std::int64_t i = 0; i < n134; ++i) walk.push_back("d" + d(i));
        for (std::int64_t i = 0; i < n133; ++i) walk.push_back("r" + d(i));
        for (std::size_t g = 0; g < mv.size(); ++g) {
            if (mv[g] != 0) walk.push_back("m" + d(static_cast<std::int64_t>(g)));
        }
        if (walk.size() > 12U) walk.resize(12U);
        v["pins"].push_back(d(n132) + " " + d(n134) + " " + d(n133) + " " + j(mv) + " -> " + js(walk));
    }
    {
        struct Edit {
            std::string label;
            std::map<std::string, std::int64_t> i;
            std::vector<std::pair<std::string, std::int64_t>> motive;
        };
        for (const Edit& e : std::vector<Edit>{{"-", {}, {}},
                                               {"drive_permille=1", {{"drive_permille", 1}}, {}},
                                               {"drive_ppm=1000001", {{"drive_ppm", 1000001}}, {}},
                                               {"drive_ppm=-1", {{"drive_ppm", -1}}, {}},
                                               {"record_span_permille=1001", {{"record_span_permille", 1001}}, {}},
                                               {"record_margin_years=1001", {{"record_margin_years", 1001}}, {}},
                                               {"occasion_years=1001", {{"occasion_years", 1001}}, {}},
                                               {"return_permille=1001", {{"return_permille", 1001}}, {}},
                                               {"drive_motive_permille=just:4001,dark:0,war:0", {},
                                                {{"just", 4001}, {"dark", 0}, {"war", 0}}}}) {
            Tuning038 t = shipped_038();
            for (const auto& [k, x] : e.i) t.i[k] = x;
            if (!e.motive.empty()) t.r["drive_motive_permille"] = e.motive;
            v["tuning_messages"].push_back(e.label + " -> " + js(tuning_messages(t), " | "));
        }
    }
    for (const Field038& f : fields_038()) v["defaults"].push_back(f.name + " -> " + j(f.shipped) + " " + j(f.code_default));
    {
        const std::vector<DefIn> g = defs_in_038();
        const auto edit = [&](const std::string& key, const std::function<void(DefIn&)>& fn) {
            std::vector<DefIn> out = g;
            for (DefIn& x : out) {
                if (x.key == key) fn(x);
            }
            return out;
        };
        const CultureForms shipped_cf = fa03api::culture_forms();
        v["data_messages"].push_back("shipped -> " + js(data_messages(g, shipped_cf), " | "));
        v["data_messages"].push_back("unknown -> " + js(data_messages(edit("thieves", [](DefIn& x) { x.occasions = {"trade", "riot"}; }), {}), " | "));
        v["data_messages"].push_back("repeated -> " + js(data_messages(edit("coven", [](DefIn& x) { x.occasions = {"pestilence", "pestilence"}; }), {}), " | "));
        v["data_messages"].push_back("form -> " + js(data_messages(edit("college", [](DefIn& x) { x.forms[0] = "The Collegium of {place}"; }), {}), " | "));
        v["data_messages"].push_back("house -> " + js(data_messages(edit("warband", [](DefIn& x) { x.house_forms[0] = "The Great Pit"; }), {}), " | "));
        v["data_messages"].push_back("culture -> " + js(data_messages(g, {{"dwarven", {{"company", {"The Hammers of {place}", "The Company of the {emblem}"}}}}}), " | "));
    }
    for (const fa03aapi::GuildDef038& x : fa03aapi::guild_defs_038()) {
        v["shipped_lists"].push_back(x.key + " -> " + d(static_cast<std::int64_t>(x.emblems.size())) + " " +
                                     d(static_cast<std::int64_t>(x.forms.size())) + " " +
                                     d(static_cast<std::int64_t>(x.house_forms.size())) + " " + w_(x.occasions) + " " +
                                     w_(x.founders));
    }
    return v;
}

}  // namespace fa03a_f

namespace fa03a_check {

using fa03_check::I;
using fa03_check::null_at;
using fa03_check::Row;
using fa03_check::World;
using fa03_f::d;

// 6 item 3 on rows: occ(s, c, Y) of 132 e recomputed from the log (the events with a smaller id).
inline std::pair<std::int64_t, std::int64_t> occasion_of_rows(const World& w, std::int64_t e, const fa03_check::Limits& l) {
    const std::int64_t s = w.val(e, "guild_kind"), c = w.one(e, "civilization"), Y = w.year(e);
    const auto ot = l.t.i.find("occasion_years");
    const std::int64_t ny = ot == l.t.i.end() ? 0 : ot->second;
    const auto oc = l.occasions.find(s);
    const std::set<std::int64_t> cl = fa03a_f::classes_of(oc == l.occasions.end() ? std::vector<std::string>{} : oc->second);
    if (ny == 0 || cl.empty()) return {0, 0};
    std::pair<std::int64_t, std::int64_t> best{0, 0};
    for (const fa03_f::OccKind& k : fa03_f::occ_kinds()) {
        if (cl.count(k.cls) == 0U) continue;
        for (const std::int64_t x : w.of(k.key)) {
            if (x >= e || w.year(x) < Y - ny || w.year(x) > Y || x <= best.second) continue;
            bool names = false;
            for (const std::string& r : k.roles) {
                const auto ids = w.w.role(x, r);
                names = names || std::find(ids.begin(), ids.end(), c) != ids.end();
            }
            if (names) best = {k.cls, x};
        }
    }
    return best;
}

// The emblems of each guild kind in a content (order -> emblems), for 6 item 8.
inline std::map<std::int64_t, std::vector<std::string>> emblems_of(const worldgen::data::ContentSet& c) {
    std::map<std::int64_t, std::vector<std::string>> out;
    for (const worldgen::data::KindContent& k : c.kinds) {
        if (k.kind != "guild") continue;
        for (const worldgen::data::Definition& def : k.definitions) {
            std::vector<std::string> ws;
            if (const worldgen::data::Value* v = def.record.find("emblems"); v != nullptr) {
                for (const worldgen::data::Value& x : v->as_array()) ws.push_back(x.as_string());
            }
            out[def.record.get_int("order")] = ws;
        }
    }
    return out;
}

// 6 (items 3, 5, 6, 7, 8 in their row parts): the reference's violations_038 texts.
inline std::vector<std::string> violations(const World& w, const fa03_check::Limits& l,
                                           const std::map<std::int64_t, std::vector<std::string>>& emblems) {
    std::vector<std::string> out;
    for (const std::int64_t e : w.of("guild_founded")) {   // 3
        const auto want = occasion_of_rows(w, e, l);
        const std::int64_t o = w.val(e, "occasion");
        const auto cs = w.causes(e);
        if (o != want.first) {
            out.push_back("6.3: e" + d(e) + " occasion " + d(o) + ", the log gives " + d(want.first) + " (e" + d(want.second) + ")");
        } else if (want.first != 0 && std::find(cs.begin(), cs.end(), want.second) == cs.end()) {
            out.push_back("6.3: e" + d(e) + " does not cite its occasion e" + d(want.second));
        }
    }
    const auto ch = w.chapters();
    std::set<std::int64_t> seen;
    const std::int64_t ry = l.t.i.count("return_years") != 0U ? l.t.i.at("return_years") : 0;
    for (const std::int64_t e : w.of("chapter_opened")) {   // 5
        if (w.val(e, "how") != 5) continue;
        const auto cs = w.causes(e);
        const std::int64_t x = cs.empty() ? 0 : cs[0];
        const std::int64_t g = w.one(e, "guild"), c = w.one(e, "civilization"), y = w.year(e);
        if (w.key(x) != "guild_driven_out" || y < w.year(x) + ry) out.push_back("6.5: e" + d(e) + " returns before the bar of e" + d(x));
        if (seen.count(x) != 0U) out.push_back("6.5: e" + d(e) + " is a second return of e" + d(x));
        seen.insert(x);
        for (const Row* q : ch) {
            if (I(*q, 1) == g && I(*q, 7) < e && (I(*q, 8) == 0 || I(*q, 8) > e) && w.stl(I(*q, 3)) != nullptr &&
                w.owner_at(I(*q, 3), y - 1) == c) {
                out.push_back("6.5: e" + d(e) + " returns to c" + d(c) + ", which g" + d(g) + " reached (s" + d(I(*q, 3)) + ")");
                break;
            }
        }
        const auto named_all = w.w.role(x, "settlement");
        bool any_named = false;
        for (const std::int64_t u : named_all) any_named = any_named || (w.owned_in(u, y, c) && w.standing_at_end(u));
        if (any_named && std::find(named_all.begin(), named_all.end(), w.one(e, "settlement")) == named_all.end()) {
            out.push_back("6.5: e" + d(e) + " returns to s" + d(w.one(e, "settlement")) + " though e" + d(x) + " named towns of c" + d(c));
        }
    }
    for (const std::int64_t e : w.of("guild_house_moved")) {   // 6 (reading R-T6)
        const std::int64_t g = w.one(e, "guild"), u = w.one(e, "settlement");
        std::map<std::int64_t, std::int64_t> houses;   // settlement -> site
        for (const auto& [sid, st] : w.w.site) {
            if (I(*st, 2) == fa03_check::HOUSE && I(*st, 10) < e && (I(*st, 12) == 0 || I(*st, 12) >= e) &&
                w.guild_of_site(sid) != g) {
                houses[I(*st, 6)] = sid;
            }
        }
        if (houses.count(u) != 0U && w.val(e, "opened") == 0) {
            for (const Row* q : ch) {
                if (I(*q, 1) == g && I(*q, 7) < e && (I(*q, 8) == 0 || I(*q, 8) > e) && houses.count(I(*q, 3)) == 0U &&
                    I(*q, 3) != u && w.standing_at_end(I(*q, 3))) {
                    out.push_back("6.6: e" + d(e) + " moves fa" + d(g) + "'s house to s" + d(u) + ", which holds si" +
                                  d(houses.at(u)) + ", while s" + d(I(*q, 3)) + " was free");
                    break;
                }
            }
        }
    }
    const auto pins = fa03_check::summary_pins(w);   // 7
    for (const std::int64_t e : w.of("guild_founded")) {
        if (std::find(pins.begin(), pins.end(), e) == pins.end()) out.push_back("6.7: 132 e" + d(e) + " is not pinned");
    }
    for (const Row* f : w.guilds()) {   // 8
        const std::int64_t g = I(*f, 0);
        const std::string name = fa03_check::S(*f, 1);
        std::vector<std::string> ems;
        const auto it = emblems.find(w.subkind(g));
        if (it != emblems.end()) {
            for (const std::string& x : it->second) {
                if (name.find(x) != std::string::npos) ems.push_back(x);
            }
        }
        if (ems.empty()) {
            out.push_back("6.8: fa" + d(g) + " " + name + " holds no emblem of its kind");
            continue;
        }
        for (const auto& [sid, st] : w.w.site) {
            if (I(*st, 2) != fa03_check::HOUSE || w.guild_of_site(sid) != g) continue;
            const std::string hn = fa03_check::S(*st, 1);
            const bool shares = std::any_of(ems.begin(), ems.end(), [&](const std::string& x) { return hn.find(x) != std::string::npos; });
            if (!shares) out.push_back("6.8: house si" + d(sid) + " " + hn + " does not share fa" + d(g) + "'s emblem");
        }
    }
    std::set<std::string> places;
    for (const auto& [u, st] : w.w.stl) places.insert(fa03_check::S(*st, 1));
    std::vector<std::string> names;
    for (const Row* f : w.guilds()) names.push_back(fa03_check::S(*f, 1));
    for (const auto& [sid, st] : w.w.site) {
        if (I(*st, 2) == fa03_check::HOUSE) names.push_back(fa03_check::S(*st, 1));
    }
    for (const std::string& nm : names) {
        for (const std::string& p : places) {
            const std::string tail = " of " + p;
            if (nm.size() > tail.size() && nm.compare(nm.size() - tail.size(), tail.size(), tail) == 0 &&
                fa03a_f::has_of_word(nm.substr(0, nm.size() - tail.size()))) {
                out.push_back("6.8: " + nm + " holds \"of\" twice through the fallback");
            }
        }
    }
    return out;
}

}  // namespace fa03a_check
