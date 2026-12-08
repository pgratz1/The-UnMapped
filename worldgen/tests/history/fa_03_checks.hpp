#pragma once

// FA-03 (docs/specs/fa-03-guilds.md r1): the C++ port of fa_03_guilds_reference.py's formulas and rows checks.
//   - fa03_f: the arithmetic and decisions of 1, 2, 4.1 to 4.6, 5.1 to 5.4, 6, 7, 10.2, 10.4 and 11.1 and the formula
//     vectors of worldgen/tests/golden/fa-03-guilds.txt (runs before integration: it checks the port against the
//     reference);
//   - fa03_check: the rows of a world file (WorldReader::table_rows, no new row type), the reader checks G1 to G12 of
//     12.2 with their messages (reading F-T7's prefixes), the invariants of 15 that rows show, the draw-level replay
//     (reading F-T1) and the stats of 13.1 item 7, as the reference computes them.

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "fa_03_api.hpp"
#include "p5_08_checks.hpp"

namespace fa03_f {

using U = std::uint64_t;
inline constexpr std::int64_t ONE = std::int64_t{1} << 32;
inline constexpr std::uint64_t VEC_SEED = 42;
inline constexpr std::int64_t NONE_L = -1;   // a tick step

inline std::string d(std::int64_t x) { return std::to_string(x); }
inline std::string du(U x) { return std::to_string(x); }
inline std::string Ls(std::int64_t L) { return L == NONE_L ? "-" : d(L); }
inline std::string j(const std::vector<std::int64_t>& xs) {
    if (xs.empty()) return "-";
    std::string s;
    for (std::size_t i = 0; i < xs.size(); ++i) s += (i != 0U ? " " : "") + d(xs[i]);
    return s;
}
inline std::string js(const std::vector<std::string>& xs, const std::string& sep = " ") {
    if (xs.empty()) return "-";
    std::string s;
    for (std::size_t i = 0; i < xs.size(); ++i) s += (i != 0U ? sep : "") + xs[i];
    return s;
}

inline U D(std::uint64_t seed, const std::string& stream, std::int64_t year, std::int64_t a, std::int64_t b,
           std::int64_t k) {
    return fa01api::draw(seed, stream, year, a, b, k);
}
inline const std::string& stream(std::size_t i) { return fa03api::streams().at(i); }
inline bool chance_pm(U u, std::int64_t p) {
    return static_cast<std::int64_t>(u >> 32U) < std::min(ONE, p * ONE / 1000);
}
inline std::int64_t quiet_p(std::int64_t p, std::int64_t L) { return L == NONE_L ? p : std::min<std::int64_t>(1000, p * L); }

// FA-03a (docs/specs/fa-03a-guild-followups.md r1) 1.2 and 1.4, used by the 0.38.0 branches of the checks below.
struct RecordYear {
    std::int64_t to = 0, from = 0, rec = 0;
};
inline RecordYear record_year(std::int64_t yo, std::int64_t yl, std::int64_t span, std::int64_t margin, U u) {
    RecordYear r;
    r.to = std::max(yo, yl - margin);
    r.from = std::max(yo, r.to - (yl - yo) * span / 1000);
    r.rec = r.from + static_cast<std::int64_t>(u % static_cast<U>(r.to - r.from + 1));
    return r;
}
inline bool chance_ppm(U u, std::int64_t p) {
    return static_cast<std::int64_t>(u >> 32U) < std::min(ONE, p * ONE / 1000000);
}
inline std::int64_t drive_ppm_p(std::int64_t ppm, std::int64_t factor, std::int64_t L) {
    const std::int64_t p = std::min<std::int64_t>(1000000, ppm * factor / 1000);
    return L == NONE_L ? p : std::min<std::int64_t>(1000000, p * L);
}
// FA-03a 1.1: the occasion classes (kind key, kind id, class, the roles that must name c), in key order.
struct OccKind {
    std::string key;
    std::int64_t id = 0, cls = 0;
    std::vector<std::string> roles;
};
inline const std::vector<OccKind>& occ_kinds() {
    static const std::vector<OccKind> v = {
        {"artifact_corrupted", 117, 7, {"civilization"}},  {"cult_suppressed", 108, 5, {"civilization"}},
        {"divine_monster", 103, 4, {"civilization"}},      {"famine", 11, 3, {"civilization"}},
        {"monster_raid", 48, 4, {"civilization"}},         {"peace", 27, 1, {"winner", "loser"}},
        {"plague_outbreak", 37, 3, {"civilization"}},      {"sacked", 25, 2, {"attacker", "defender"}},
        {"settlement_captured", 26, 2, {"attacker", "defender"}}, {"settlement_overrun", 49, 4, {"civilization"}},
        {"succession_disputed", 81, 8, {"civilization"}},  {"trade_opened", 72, 6, {"partner_a", "partner_b"}},
        {"truce", 28, 1, {"parties"}},                     {"tyranny", 120, 7, {"civilization"}},
        {"war_won", 34, 1, {"winner", "loser"}}};
    return v;
}
inline const OccKind* occ_kind(const std::string& key) {
    for (const OccKind& k : occ_kinds()) {
        if (k.key == key) return &k;
    }
    return nullptr;
}
inline const std::vector<std::string>& occ_words() {
    static const std::vector<std::string> v = {"war_end", "fallen_city",   "pestilence", "monsters",
                                               "cult_put_down", "trade", "dark_reign", "throne_disputed"};
    return v;
}
inline std::int64_t band_of(std::int64_t fit, std::int64_t s, std::int64_t side) {
    if (fit == 0) return side == 2 ? 2 : 1;
    if (fit == 8) return 2 + s;
    return 0;
}
// G13 on values (reading R-T1): `classes` the classes of the 132's causes naming its civilization in the class's
// role, of a year not after it; side < 0: no guild_kind row.
inline bool g13_ok(std::int64_t o, std::int64_t b, std::int64_t fit, std::int64_t s, std::int64_t side,
                   const std::vector<std::int64_t>& classes) {
    const bool ok = o == 0 ? classes.empty() : std::count(classes.begin(), classes.end(), o) == 1;
    return ok && side >= 0 && b == band_of(fit, s, side);
}

// 1: sides
inline std::int64_t side_of_camp(std::int64_t camp) { return camp == 2 ? 2 : 1; }
inline std::pair<std::int64_t, std::int64_t> effective_side(std::int64_t K, const std::set<std::int64_t>& present) {
    if (K == 0) return {0, 0};
    return present.count(K) != 0U ? std::make_pair(K, std::int64_t{0}) : std::make_pair(std::int64_t{0}, std::int64_t{1});
}
inline bool of_side(std::int64_t Kp, std::int64_t side_c) { return Kp == 0 || side_c == Kp; }

// 4.1
inline std::pair<std::int64_t, std::int64_t> windows(std::int64_t E, std::int64_t o, std::int64_t la) {
    return {E * o / 1000, E * la / 1000};
}
inline std::string found_decision(std::int64_t Y, std::int64_t E, std::int64_t o, std::int64_t la, bool cand, U u,
                                  std::int64_t p, std::int64_t L = NONE_L, bool budget = true) {
    const auto [yo, yl] = windows(E, o, la);
    if (Y < yo) return "open";
    if (Y < yl) {
        if (!cand) return "none";
        if (L != NONE_L && !budget) return "budget";
        return chance_pm(u, quiet_p(p, L)) ? "drawn-yes" : "drawn-no";
    }
    return cand ? "certain" : "record";
}

// 2: candidates
struct Standing {
    std::int64_t role = 0, civ = 1, status = 1, skill = 0, battles_won = 0, slain = 0, tower = 0, host = 0,
                 place_region = 0, exile_event = 0;
    bool bc = false, cites117 = false;
    std::int64_t tower_settlement = 0;
};
struct T {
    std::int64_t skill_min = 780, battles_min = 3, slain_min = 1;
};
inline bool is_candidate(std::int64_t fit, const Standing& s, const T& t) {
    const std::int64_t r = s.role, st = s.status;
    switch (fit) {
        case 0: return r == 3 && st == 1 && !s.bc && (s.skill >= t.skill_min || s.battles_won >= t.battles_min);
        case 1: return r == 4 && st == 1 && !s.bc && s.slain >= t.slain_min;
        case 2: return r == 5 && st == 1 && s.tower != 0;
        case 3: return r == 2 && st == 2 && s.host != 0;
        case 4: return (r == 2 || r == 3 || r == 4) && st == 2 && s.host != 0 && !s.bc;
        case 5: return r == 4 && s.bc;
        case 6: return r == 3 && st == 1 && s.bc;
        case 7: return (r == 3 || r == 4) && st == 2 && s.exile_event != 0 && s.cites117;
        default: return false;
    }
}
inline std::vector<std::int64_t> candidate_order(std::int64_t fit, std::vector<std::int64_t> ids,
                                                 const std::map<std::int64_t, Standing>& st) {
    std::sort(ids.begin(), ids.end(), [&](std::int64_t a, std::int64_t b) {
        const Standing& x = st.at(a);
        const Standing& y = st.at(b);
        if (fit == 0) return std::make_tuple(-x.battles_won, -x.skill, a) < std::make_tuple(-y.battles_won, -y.skill, b);
        if (fit == 1) return std::make_pair(-x.slain, a) < std::make_pair(-y.slain, b);
        return a < b;
    });
    return ids;
}
inline std::vector<Standing> vector_standings() {
    auto s = [](std::int64_t role, std::int64_t status = 1) {
        Standing x;
        x.role = role;
        x.status = status;
        return x;
    };
    std::vector<Standing> v;
    Standing x;
    x = s(3); x.skill = 780; v.push_back(x);
    x = s(3); x.skill = 779; v.push_back(x);
    x = s(3); x.battles_won = 3; v.push_back(x);
    x = s(3); x.skill = 900; x.battles_won = 2; v.push_back(x);
    x = s(3); x.skill = 900; x.bc = true; v.push_back(x);
    x = s(3, 2); x.skill = 900; v.push_back(x);
    x = s(4); x.slain = 1; v.push_back(x);
    x = s(4); v.push_back(x);
    x = s(4); x.slain = 5; x.bc = true; v.push_back(x);
    x = s(4, 2); x.slain = 3; v.push_back(x);
    x = s(5); x.tower = 7; v.push_back(x);
    x = s(5); v.push_back(x);
    x = s(5, 2); x.tower = 7; v.push_back(x);
    x = s(2, 2); x.host = 4; v.push_back(x);
    x = s(2, 2); v.push_back(x);
    x = s(2, 1); x.host = 4; v.push_back(x);
    x = s(3, 2); x.host = 4; v.push_back(x);
    x = s(4, 2); x.host = 4; x.bc = true; v.push_back(x);
    x = s(1, 2); x.host = 4; v.push_back(x);
    x = s(3, 1); x.bc = true; v.push_back(x);
    x = s(3, 2); x.bc = true; v.push_back(x);
    x = s(3, 2); x.exile_event = 50; x.cites117 = true; v.push_back(x);
    x = s(4, 2); x.exile_event = 50; v.push_back(x);
    x = s(4, 2); x.cites117 = true; v.push_back(x);
    x = s(2, 2); x.exile_event = 50; x.cites117 = true; v.push_back(x);
    return v;
}

// 4.2: places
struct Town {
    std::int64_t owner = 0;
    bool standing = false, visible = false;
    std::int64_t pop = 0, region = 0;
};
struct Places {
    std::map<std::int64_t, Town> stl;
    std::map<std::int64_t, std::int64_t> cap;
    std::set<std::int64_t> live;
    std::map<std::int64_t, std::int64_t> side;
    [[nodiscard]] bool ok(std::int64_t u) const {
        const auto it = stl.find(u);
        return it != stl.end() && it->second.standing && it->second.visible;
    }
    [[nodiscard]] std::int64_t most_populous(const std::vector<std::int64_t>& us) const {
        std::int64_t best = 0;
        for (const std::int64_t u : us) {
            if (!ok(u)) continue;
            if (best == 0 || std::make_pair(-stl.at(u).pop, u) < std::make_pair(-stl.at(best).pop, best)) best = u;
        }
        return best;
    }
    [[nodiscard]] std::int64_t own(std::int64_t c) const {
        const auto it = cap.find(c);
        const std::int64_t u = it == cap.end() ? 0 : it->second;
        if (ok(u)) return u;
        std::vector<std::int64_t> us;
        for (const auto& [v, x] : stl) {
            if (x.owner == c) us.push_back(v);
        }
        return most_populous(us);
    }
    [[nodiscard]] std::int64_t wild(std::int64_t region) const {
        std::vector<std::int64_t> us;
        for (const auto& [v, x] : stl) {
            if (x.region == region && live.count(x.owner) != 0U) us.push_back(v);
        }
        return most_populous(us);
    }
    [[nodiscard]] std::int64_t place(std::int64_t fit, const Standing& s, std::int64_t Kp) const {
        std::int64_t u = 0;
        if (fit == 0 || fit == 1 || fit == 6) {
            u = own(s.civ);
        } else if (fit == 2) {
            u = s.tower_settlement != 0 && ok(s.tower_settlement) ? s.tower_settlement : own(s.civ);
        } else if (fit == 3 || fit == 4) {
            u = s.host != 0 ? own(s.host) : wild(s.place_region);
        } else if (fit == 5) {
            u = wild(s.place_region);
        } else if (fit == 7) {
            u = s.host != 0 ? own(s.host) : 0;
            if (u == 0) u = wild(s.place_region);
        }
        if (u == 0) return 0;
        const std::int64_t o = stl.at(u).owner;
        return live.count(o) != 0U && of_side(Kp, side.at(o)) ? u : 0;
    }
};
inline Places vector_places() {
    Places p;
    auto S = [](std::int64_t o, bool st, bool vi, std::int64_t pop, std::int64_t r) { return Town{o, st, vi, pop, r}; };
    p.stl = {{10, S(1, true, true, 500, 1)},  {11, S(1, true, true, 900, 1)},  {20, S(2, false, true, 800, 2)},
             {21, S(2, true, true, 300, 2)},  {22, S(2, true, true, 300, 3)},  {30, S(3, true, false, 700, 3)},
             {31, S(3, true, true, 200, 3)},  {40, S(4, true, true, 999, 1)},  {41, S(1, true, true, 900, 4)}};
    p.cap = {{1, 10}, {2, 20}, {3, 30}, {4, 40}};
    p.live = {1, 2, 3};
    p.side = {{1, 1}, {2, 1}, {3, 2}, {4, 2}};
    return p;
}

// 4.3
inline std::int64_t weighted_realm(std::vector<std::int64_t> C, const std::map<std::int64_t, std::int64_t>& pop, U u) {
    std::sort(C.begin(), C.end());
    std::int64_t W = 0;
    std::vector<std::int64_t> w;
    for (const std::int64_t c : C) {
        const auto it = pop.find(c);
        w.push_back(std::max<std::int64_t>(1, it == pop.end() ? 0 : it->second));
        W += w.back();
    }
    const std::int64_t x = static_cast<std::int64_t>(u % static_cast<U>(W));
    std::int64_t acc = 0;
    for (std::size_t i = 0; i < C.size(); ++i) {
        acc += w[i];
        if (acc > x) return C[i];
    }
    return 0;
}

// 4.6
inline std::string replace_all(std::string s, const std::string& a, const std::string& b) {
    for (std::size_t at = s.find(a); at != std::string::npos; at = s.find(a, at + b.size())) s.replace(at, a.size(), b);
    return s;
}
inline std::string fill(const std::string& form, const std::string& emblem, const std::string& place = "",
                        const std::string& founder = "") {
    return replace_all(replace_all(replace_all(form, "{emblem}", emblem), "{place}", place), "{founder}", founder);
}
inline bool repeats_word(const std::string& name) {
    std::set<std::string> seen;
    std::string w;
    const auto flush = [&]() {
        bool rep = false;
        if (w.size() >= 4U) rep = !seen.insert(w).second;
        w.clear();
        return rep;
    };
    for (const char ch : name) {
        const bool letter = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
        if (letter) {
            w += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        } else if (flush()) {
            return true;
        }
    }
    return flush();
}
inline bool name_ok(const std::string& n, const std::set<std::string>& reg, const std::set<std::string>& banned) {
    return reg.count(n) == 0U && banned.count(n) == 0U && !repeats_word(n);
}
// (name|emblem|attempt) or the fatal message.
inline std::string guild_name(std::uint64_t seed, std::int64_t Y, std::int64_t s, const std::string& key,
                              const std::vector<std::string>& forms, const std::vector<std::string>& emblems,
                              const std::string& place, const std::string& founder, const std::set<std::string>& reg,
                              const std::set<std::string>& banned) {
    std::string n0, e0;
    for (std::int64_t t = 0; t < 16; ++t) {
        const std::string& form = forms[static_cast<std::size_t>(D(seed, stream(2), Y, s, t, 0) % forms.size())];
        const std::string& em = emblems[static_cast<std::size_t>(D(seed, stream(2), Y, s, t, 1) % emblems.size())];
        const std::string n = fill(form, em, place, founder);
        if (t == 0) {
            n0 = n;
            e0 = em;
        }
        if (name_ok(n, reg, banned)) return n + "|" + em + "|" + d(t);
    }
    const std::string n = n0 + " of " + place;
    if (name_ok(n, reg, banned)) return n + "|" + e0 + "|16";
    return "history: guilds: no name for guild " + key;
}
inline std::string house_name(std::uint64_t seed, std::int64_t Y, std::int64_t h, const std::string& key,
                              const std::vector<std::string>& forms, const std::string& emblem,
                              const std::string& place, const std::set<std::string>& reg,
                              const std::set<std::string>& banned) {
    std::string n0;
    for (std::int64_t t = 0; t < 16; ++t) {
        const std::string n = fill(forms[static_cast<std::size_t>(D(seed, stream(3), Y, h, t, 0) % forms.size())],
                                   emblem, place);
        if (t == 0) n0 = n;
        if (name_ok(n, reg, banned)) return n + "|" + d(t);
    }
    const std::string n = n0 + " of " + place;
    if (name_ok(n, reg, banned)) return n + "|16";
    return "history: guilds: no name for guild " + key;
}

// 5.1, 5.3, 5.4, 6, 7
inline std::int64_t closing(bool standing, std::int64_t Kp, std::int64_t owner_side) {
    if (!standing) return 1;
    if (Kp != 0 && owner_side != Kp) return 2;
    return 0;
}
struct GTown {
    std::int64_t kind = 0;
    bool standing = false, visible = false;
    std::int64_t pop = 0;
    bool chapter = false;
    std::optional<std::int64_t> closed_at;
};
inline std::int64_t growth_target(const std::map<std::int64_t, GTown>& towns, std::int64_t min_kind, std::int64_t Y,
                                  std::int64_t reopen, std::int64_t n_c, std::int64_t realm_max) {
    if (n_c >= realm_max) return 0;
    std::int64_t best = 0;
    for (const auto& [u, x] : towns) {
        if (!(x.standing && x.visible && x.kind >= min_kind && !x.chapter)) continue;
        if (x.closed_at && *x.closed_at > Y - reopen) continue;
        if (best == 0 || std::make_pair(-x.pop, u) < std::make_pair(-towns.at(best).pop, best)) best = u;
    }
    return best;
}
using PL = std::vector<std::pair<std::int64_t, std::int64_t>>;
inline PL link_list(const PL& partners, std::int64_t ov, const std::vector<std::int64_t>& vas,
                    const std::map<std::int64_t, std::int64_t>& bond) {
    std::map<std::int64_t, std::int64_t> m(partners.begin(), partners.end());
    if (ov != 0 && m.count(ov) == 0U) m[ov] = bond.at(ov);
    for (const std::int64_t v : vas) {
        if (m.count(v) == 0U) m[v] = bond.at(v);
    }
    return {m.begin(), m.end()};
}
inline std::int64_t link_code(const std::string& key) {
    return key == "trade_opened" ? 2 : key == "vassal_submitted" ? 3 : 1;   // "" (no event) and alliance_formed: 1
}
inline std::optional<std::pair<std::int64_t, std::int64_t>> spread_source(const PL& L, const std::set<std::int64_t>& S) {
    for (const auto& x : L) {
        if (S.count(x.first) != 0U) return x;
    }
    return std::nullopt;
}
inline std::int64_t house_how(const std::string& closing_key, std::int64_t ruin_event, std::int64_t closing_event) {
    if (closing_key == "guild_driven_out") return 2;
    return closing_event == ruin_event ? 0 : 1;
}
inline std::int64_t motive(bool corrupted, std::int64_t s, bool founders_live, std::int64_t founders_civ,
                           std::int64_t c, std::int64_t war, bool hidden, std::int64_t tau) {
    if (corrupted && s != 6) return 1;
    if (founders_live && founders_civ != c && war != 0) return 2;
    if (hidden && tau == 4) return 0;
    return -1;
}
inline std::int64_t drive_p(std::int64_t p, std::int64_t f, std::int64_t L = NONE_L) {
    return quiet_p(std::min<std::int64_t>(1000, std::min<std::int64_t>(1000000, p * f / 1000)), L);
}
inline std::int64_t telling_founded(std::int64_t g) { return g % 3; }
inline std::int64_t telling_chapter(std::int64_t g, std::int64_t u) { return (g + u) % 3; }
inline std::int64_t telling_driven(std::int64_t g, std::int64_t c) { return (g + c) % 3; }
inline std::int64_t telling_moved(std::int64_t g, std::int64_t h) { return (g + h) % 3; }

// 10.4 and 10.2's checks
struct TV {   // a tuning value: an int, or a record (key, value) in its given order
    bool rec = false;
    std::int64_t v = 0;
    std::vector<std::pair<std::string, std::int64_t>> r;
};
inline std::map<std::string, TV> shipped_values() {
    std::map<std::string, TV> m;
    for (const fa03api::Field& f : fa03api::fields()) {
        TV x;
        x.rec = f.record;
        if (f.record) {
            for (std::size_t i = 0; i < 3U; ++i) x.r.emplace_back(fa03api::motive_keys()[i], f.shipped[i]);
        } else {
            x.v = f.shipped[0];
        }
        m[f.name] = x;
    }
    return m;
}
inline std::vector<std::string> tuning_messages(const std::map<std::string, TV>& t) {
    std::vector<std::string> out;
    for (const fa03api::Field& f : fa03api::fields()) {
        const TV& x = t.at(f.name);
        if (f.record) {
            bool shape = x.rec && x.r.size() == 3U;
            for (std::size_t i = 0; shape && i < 3U; ++i) shape = x.r[i].first == fa03api::motive_keys()[i];
            if (!shape) {
                out.push_back(f.name + " is not a motive record");
                continue;
            }
            for (const auto& [k, v] : x.r) {
                if (v < f.lo || v > f.hi) {
                    out.push_back(f.name + "." + k + " " + d(v) + " outside [" + d(f.lo) + ", " + d(f.hi) + "]");
                }
            }
        } else if (x.v < f.lo || x.v > f.hi) {
            out.push_back(f.name + " " + d(x.v) + " outside [" + d(f.lo) + ", " + d(f.hi) + "]");
        }
    }
    if (!out.empty()) return out;
    if (t.at("spread_permille").v < t.at("word_permille").v) {
        out.push_back("spread_permille " + d(t.at("spread_permille").v) + " is below word_permille " +
                      d(t.at("word_permille").v));
    }
    return out;
}
inline std::vector<std::string> data_messages(const std::vector<fa03api::GuildDef>& defs) {
    std::vector<std::string> out;
    std::vector<std::int64_t> orders;
    std::vector<std::string> sides;
    for (const auto& g : defs) {
        orders.push_back(g.order);
        sides.push_back(g.side);
    }
    std::sort(orders.begin(), orders.end());
    std::sort(sides.begin(), sides.end());
    if (orders != std::vector<std::int64_t>{1, 2, 3, 4, 5, 6}) out.push_back("guild definitions are not six with order 1 to 6");
    if (sides != std::vector<std::string>{"both", "both", "bright", "bright", "dark", "dark"}) {
        out.push_back("guild sides are not two bright, two dark and two both");
    }
    std::vector<fa03api::GuildDef> by_key = defs;
    std::sort(by_key.begin(), by_key.end(), [](const auto& a, const auto& b) { return a.key < b.key; });
    for (const auto& g : by_key) {
        if (!(g.open_permille < g.late_permille)) {
            out.push_back("guild " + g.key + " open_permille " + d(g.open_permille) + " is not below late_permille " +
                          d(g.late_permille));
        }
        for (const std::string& w : g.founders) {
            const auto& fk = fa03api::fit_keys();
            if (std::find(fk.begin(), fk.begin() + 8, w) == fk.begin() + 8) {
                out.push_back("guild " + g.key + " founder " + w + " is unknown");
            }
        }
    }
    return out;
}

// The vectors of the golden file, in the reference's plain form.
inline std::map<std::string, std::vector<std::string>> vectors() {
    std::map<std::string, std::vector<std::string>> v;
    for (const std::int64_t c : {0, 1, 2}) v["sides"].push_back(d(c) + " -> " + d(side_of_camp(c)));
    for (const std::int64_t K : {0, 1, 2}) {
        for (const std::vector<std::int64_t>& ps : std::vector<std::vector<std::int64_t>>{{}, {1}, {2}, {1, 2}}) {
            const auto [Kp, r] = effective_side(K, std::set<std::int64_t>(ps.begin(), ps.end()));
            v["effective_side"].push_back(d(K) + " " + j(ps) + " -> " + d(Kp) + " " + d(r) + " " +
                                          d(of_side(Kp, 1) ? 1 : 0) + " " + d(of_side(Kp, 2) ? 1 : 0));
        }
    }
    for (const std::int64_t E : {2000, 6000, 10000, 12000, 4999}) {
        for (const auto& [o, la] : PL{{200, 650}, {250, 700}, {300, 750}, {350, 800}, {50, 300}, {0, 1000}}) {
            const auto [yo, yl] = windows(E, o, la);
            v["windows"].push_back(d(E) + " " + d(o) + " " + d(la) + " -> " + d(yo) + " " + d(yl));
        }
    }
    for (const std::int64_t p : {0, 2, 4, 12, 300, 1000}) {
        for (const std::int64_t L : {NONE_L, std::int64_t{1}, std::int64_t{7}, std::int64_t{50}, std::int64_t{400}}) {
            v["quiet_p"].push_back(d(p) + " " + Ls(L) + " -> " + d(quiet_p(p, L)));
        }
    }
    for (const std::int64_t p : {0, 1, 4, 12, 200, 999, 1000}) {
        const std::int64_t th = std::min(ONE, p * ONE / 1000);
        std::set<U> us = {0};
        us.insert(static_cast<U>(std::max<std::int64_t>(0, th - 1)) << 32U);
        if (th < ONE) {
            us.insert(static_cast<U>(th) << 32U);
            us.insert((static_cast<U>(th) << 32U) | 0xFFFFFFFFULL);
        }
        for (const U u : us) v["chance_pm"].push_back(d(p) + " " + du(u) + " -> " + d(chance_pm(u, p) ? 1 : 0));
    }
    for (const std::int64_t Y : {1199, 1200, 2000, 3899, 3900, 5000}) {
        for (const int cand : {0, 1}) {
            for (const auto& [L, bud] : std::vector<std::pair<std::int64_t, int>>{{NONE_L, 1}, {3, 1}, {3, 0}}) {
                const U u = D(VEC_SEED, stream(0), Y, 1, 0, 0);
                v["found_decision"].push_back(d(Y) + " " + d(cand) + " " + Ls(L) + " " + d(bud) + " -> " +
                                              found_decision(Y, 6000, 200, 650, cand == 1, u, 200, L, bud == 1));
            }
        }
    }
    const T t;
    const std::vector<Standing> st = vector_standings();
    std::map<std::int64_t, Standing> stand;
    for (std::size_t i = 0; i < st.size(); ++i) {
        std::string bits;
        for (std::int64_t fit = 0; fit < 8; ++fit) bits += is_candidate(fit, st[i], t) ? "1" : "0";
        v["is_candidate"].push_back(d(static_cast<std::int64_t>(i)) + " -> " + bits);
        stand[static_cast<std::int64_t>(i) + 1] = st[i];
    }
    for (std::int64_t fit = 0; fit < 8; ++fit) {
        std::vector<std::int64_t> ids;
        for (const auto& [f, x] : stand) {
            if (is_candidate(fit, x, t)) ids.push_back(f);
        }
        v["candidate_order"].push_back(d(fit) + " -> " + j(candidate_order(fit, ids, stand)));
    }
    const Places pl = vector_places();
    for (std::int64_t fit = 0; fit < 8; ++fit) {
        const std::int64_t cases[][4] = {{1, 0, 1, 0}, {2, 0, 2, 0}, {3, 0, 3, 0},  {4, 0, 1, 0},
                                         {1, 2, 3, 22}, {1, 3, 2, 30}, {2, 0, 4, 11}, {1, 4, 3, 31}};
        for (const auto& c : cases) {
            Standing x;
            x.civ = c[0];
            x.host = c[1];
            x.place_region = c[2];
            x.tower_settlement = c[3];
            v["place"].push_back(d(fit) + " " + d(c[0]) + " " + d(c[1]) + " " + d(c[2]) + " " + d(c[3]) + " -> " +
                                 d(pl.place(fit, x, 0)) + " " + d(pl.place(fit, x, 1)) + " " + d(pl.place(fit, x, 2)));
        }
    }
    const std::vector<std::pair<std::vector<std::int64_t>, std::map<std::int64_t, std::int64_t>>> wr = {
        {{1}, {{1, 0}}}, {{1, 2, 3}, {{1, 10}, {2, 0}, {3, 5}}}, {{5, 2}, {{2, 3}, {5, 4}}},
        {{1, 2}, {{1, 1000000}, {2, 1}}}};
    for (const auto& [C, pop] : wr) {
        std::vector<std::int64_t> sc = C;
        std::sort(sc.begin(), sc.end());
        std::vector<std::int64_t> ws;
        std::int64_t W = 0;
        for (const std::int64_t c : sc) {
            const auto it = pop.find(c);
            ws.push_back(std::max<std::int64_t>(1, it == pop.end() ? 0 : it->second));
            W += ws.back();
        }
        const std::set<U> us = {0, 1, static_cast<U>(W - 1), static_cast<U>(W), 9, 10, 11, ~U{0}};
        for (const U u : us) {
            v["weighted_realm"].push_back(j(C) + " " + j(ws) + " " + du(u) + " -> " + d(weighted_realm(C, pop, u)));
        }
    }
    for (const char* s : {"The Company of the Grey Shield", "The Hall of the Hall", "The Iron Tusk Band",
                          "The Band of the band", "The Pit of the pit", "Thark Hold of the Hold of Khairthain",
                          "The Red Fang of Redfang", "Moon Gate Moon", "The The", "Open Door of the Open-Door",
                          "The Quiet House of the Quiet Feet"}) {
        v["repeats_word"].push_back(replace_all(s, " ", "_") + " -> " + d(repeats_word(s) ? 1 : 0));
    }
    const auto& defs = fa03api::guild_defs();
    for (std::size_t si = 0; si < defs.size(); ++si) {
        const auto& g = defs[si];
        const std::int64_t s = static_cast<std::int64_t>(si) + 1;
        const auto nm = [&](std::int64_t a) {
            return fill(g.forms[static_cast<std::size_t>(D(VEC_SEED, stream(2), 3000, s, a, 0) % g.forms.size())],
                        g.emblems[static_cast<std::size_t>(D(VEC_SEED, stream(2), 3000, s, a, 1) % g.emblems.size())],
                        "Harlford", "Berec");
        };
        for (int c = 0; c < 4; ++c) {
            std::set<std::string> taken, banned;
            if (c == 1) taken = {"x"};
            if (c == 2) {
                for (std::int64_t a = 0; a < 15; ++a) taken.insert(nm(a));
            }
            if (c == 3) banned = {nm(0)};
            v["names"].push_back(d(s) + " " + d(static_cast<std::int64_t>(taken.size())) + " " +
                                 d(static_cast<std::int64_t>(banned.size())) + " -> " +
                                 guild_name(VEC_SEED, 3000, s, g.key, g.forms, g.emblems, "Harlford", "Berec", taken,
                                            banned));
        }
        std::set<std::string> allt;
        for (const auto& f : g.forms) {
            for (const auto& e : g.emblems) allt.insert(fill(f, e, "Harlford", "Berec"));
        }
        for (int extra = 0; extra < 2; ++extra) {
            std::set<std::string> reg = allt;
            if (extra == 1) reg.insert(nm(0) + " of Harlford");
            v["names"].push_back(d(s) + " all " + d(extra) + " -> " +
                                 guild_name(VEC_SEED, 3000, s, g.key, g.forms, g.emblems, "Harlford", "Berec", reg, {}));
        }
        for (const std::int64_t h : {1, 77, 4096}) {
            v["names"].push_back("house " + d(s) + " " + d(h) + " -> " +
                                 house_name(VEC_SEED, 3000, h, g.key, g.house_forms, g.emblems[0], "Harlford", {}, {}));
        }
    }
    for (const char* cul : {"dwarven", "elven", "human"}) {
        for (const auto& g : defs) {
            std::vector<std::string> forms = g.forms;
            const auto cit = fa03api::culture_forms().find(cul);
            if (cit != fa03api::culture_forms().end()) {
                const auto fit = cit->second.find(g.key);
                if (fit != cit->second.end()) forms = fit->second;
            }
            v["forms_for"].push_back(std::string(cul) + " " + g.key + " -> " + js(forms, "|"));
        }
    }
    for (const int st_ : {0, 1}) {
        for (const std::int64_t Kp : {0, 1, 2}) {
            for (const std::int64_t side : {1, 2}) {
                v["closing"].push_back(d(st_) + " " + d(Kp) + " " + d(side) + " -> " + d(closing(st_ == 1, Kp, side)));
            }
        }
    }
    for (const auto& [a, b] : PL{{5, 4}, {5, 5}, {5, 6}}) v["closing_waits"].push_back(d(a) + " " + d(b) + " -> " + d(b < a ? 1 : 0));
    std::map<std::int64_t, GTown> towns = {{1, {3, true, true, 500, false, std::nullopt}},
                                           {2, {4, true, true, 900, true, std::nullopt}},
                                           {3, {4, true, true, 800, false, 1950}},
                                           {4, {2, true, true, 2000, false, std::nullopt}},
                                           {5, {5, false, true, 3000, false, std::nullopt}},
                                           {6, {3, true, false, 3000, false, std::nullopt}},
                                           {7, {3, true, true, 500, false, 1899}}};
    for (const std::int64_t mk : {1, 3, 4, 5}) {
        for (const std::int64_t reo : {0, 50, 100}) {
            for (const auto& [n, mx] : PL{{0, 3}, {2, 3}, {3, 3}}) {
                v["growth_target"].push_back(d(mk) + " " + d(reo) + " " + d(n) + " " + d(mx) + " -> " +
                                             d(growth_target(towns, mk, 2000, reo, n, mx)));
            }
        }
    }
    struct LLc {
        PL partners;
        std::int64_t ov;
        std::vector<std::int64_t> vas;
    };
    const auto pj = [](const PL& xs) {
        std::vector<std::string> s;
        for (const auto& [a, b] : xs) s.push_back(d(a) + ":" + d(b));
        return js(s);
    };
    for (const LLc& x : std::vector<LLc>{{{{3, 11}, {5, 0}}, 0, {}}, {{{3, 11}}, 3, {}}, {{{3, 11}}, 4, {2, 7}},
                                         {{}, 9, {1}}, {{{2, 40}}, 0, {2}}}) {
        std::map<std::int64_t, std::int64_t> bond = {{x.ov, 100 + x.ov}};
        for (const std::int64_t q : x.vas) bond[q] = 100 + q;
        v["link_list"].push_back(pj(x.partners) + " | " + d(x.ov) + " | " + j(x.vas) + " -> " +
                                 pj(link_list(x.partners, x.ov, x.vas, bond)));
    }
    for (const char* k : {"", "alliance_formed", "trade_opened", "vassal_submitted"}) {
        v["link_code"].push_back(std::string(*k == '\0' ? "-" : k) + " -> " + d(link_code(k)));
    }
    for (const auto& [L, S] : std::vector<std::pair<PL, std::set<std::int64_t>>>{
             {{{2, 5}, {4, 0}, {6, 9}}, {4, 6}}, {{{2, 5}}, {3}}, {{}, {1}}, {{{1, 3}, {2, 0}}, {1, 2}}}) {
        const auto r = spread_source(L, S);
        v["spread_source"].push_back(pj(L) + " | " + j(std::vector<std::int64_t>(S.begin(), S.end())) + " -> " +
                                     (r ? d(r->first) + ":" + d(r->second) : std::string("-")));
    }
    for (const auto& [k, r, c] : std::vector<std::tuple<std::string, std::int64_t, std::int64_t>>{
             {"sacked", 9, 9}, {"settlement_captured", 9, 12}, {"guild_driven_out", 0, 12}, {"guild_driven_out", 12, 12}}) {
        v["house_how"].push_back(k + " " + d(r) + " " + d(c) + " -> " + d(house_how(k, r, c)));
    }
    for (const int cor : {0, 1}) {
        for (const std::int64_t s : {1, 5, 6}) {
            for (const auto& fw : std::vector<std::array<std::int64_t, 3>>{{1, 2, 30}, {1, 1, 30}, {0, 2, 30}, {1, 2, 0}}) {
                for (const std::int64_t tau : {-1, 3, 4}) {
                    v["motive"].push_back(d(cor) + " " + d(s) + " " + d(fw[0]) + " " + d(fw[1]) + " " + d(fw[2]) + " " +
                                          d(tau) + " -> " +
                                          d(motive(cor == 1, s, fw[0] == 1, fw[1], 1, fw[2], s == 5 || s == 6, tau)));
                }
            }
        }
    }
    for (const std::int64_t p : {0, 2, 300, 1000}) {
        for (const std::int64_t f : {0, 1000, 1500, 2000, 4000}) {
            for (const std::int64_t L : {NONE_L, std::int64_t{1}, std::int64_t{9}, std::int64_t{400}}) {
                v["drive_p"].push_back(d(p) + " " + d(f) + " " + Ls(L) + " -> " + d(drive_p(p, f, L)));
            }
        }
    }
    for (std::int64_t a = 0; a < 7; ++a) {
        for (std::int64_t b = 0; b < 7; ++b) {
            v["tellings"].push_back(d(a) + " " + d(b) + " -> " + d(telling_founded(a)) + " " + d(telling_chapter(a, b)) +
                                    " " + d(telling_driven(a, b)) + " " + d(telling_moved(a, b)));
        }
    }
    for (std::size_t si = 0; si < 8U; ++si) {
        for (const auto& k : std::vector<std::array<std::int64_t, 4>>{{0, 0, 0, 0}, {1200, 1, 0, 0}, {3000, 6, 15, 1},
                                                                      {5999, 40, 7, 0}}) {
            v["draws"].push_back(stream(si) + " " + d(k[0]) + " " + d(k[1]) + " " + d(k[2]) + " " + d(k[3]) + " -> " +
                                 du(D(VEC_SEED, stream(si), k[0], k[1], k[2], k[3])));
        }
    }
    struct TM {
        std::string args;
        std::map<std::string, TV> edits;
    };
    const auto iv = [](std::int64_t x) { TV t2; t2.v = x; return t2; };
    const auto rv = [](std::vector<std::pair<std::string, std::int64_t>> r) { TV t2; t2.rec = true; t2.r = std::move(r); return t2; };
    const std::vector<TM> tms = {
        {"-", {}},
        {"enabled=2", {{"enabled", iv(2)}}},
        {"found_permille=-1", {{"found_permille", iv(-1)}}},
        {"realm_chapters_max=0", {{"realm_chapters_max", iv(0)}}},
        {"realm_chapters_max=17", {{"realm_chapters_max", iv(17)}}},
        {"spread_step_max=0", {{"spread_step_max", iv(0)}}},
        {"founder_skill_min=1000001", {{"founder_skill_min", iv(1000001)}}},
        {"spread_permille=1 word_permille=2", {{"spread_permille", iv(1)}, {"word_permille", iv(2)}}},
        {"spread_permille=2 word_permille=2", {{"spread_permille", iv(2)}, {"word_permille", iv(2)}}},
        {"drive_motive_permille=just:4001,dark:0,war:0", {{"drive_motive_permille", rv({{"just", 4001}, {"dark", 0}, {"war", 0}})}}},
        {"drive_motive_permille=just:1,dark:2", {{"drive_motive_permille", rv({{"just", 1}, {"dark", 2}})}}},
        {"word_years=10001", {{"word_years", iv(10001)}}}};
    for (const TM& x : tms) {
        std::map<std::string, TV> t2 = shipped_values();
        for (const auto& [k, y] : x.edits) t2[k] = y;
        v["tuning_messages"].push_back(x.args + " -> " + js(tuning_messages(t2), " | "));
    }
    std::vector<std::pair<std::string, std::vector<fa03api::GuildDef>>> dm;
    dm.emplace_back("shipped", defs);
    {
        auto x = defs;
        for (auto& g : x) g.order = g.order != 6 ? g.order : 5;
        dm.emplace_back("order", x);
    }
    {
        auto x = defs;
        for (auto& g : x) g.side = g.key == "company" ? "dark" : g.side;
        dm.emplace_back("sides", x);
    }
    {
        auto x = defs;
        for (auto& g : x) g.open_permille = g.key == "coven" ? 700 : g.open_permille;
        dm.emplace_back("window", x);
    }
    {
        auto x = defs;
        for (auto& g : x) {
            if (g.key == "thieves") g.founders = {"exile", "spy"};
        }
        dm.emplace_back("founder", x);
    }
    {
        auto x = defs;
        for (auto& g : x) {
            if (g.key == "assassins") g.founders = {"recorded"};
        }
        dm.emplace_back("recorded", x);
    }
    for (const auto& [name, ds] : dm) v["data_messages"].push_back(name + " -> " + js(data_messages(ds), " | "));
    return v;
}

}  // namespace fa03_f

namespace fa03_check {

namespace db = worldgen::db;
using p508_check::I;
using p508_check::null_at;
using p508_check::Row;
using p508_check::S;
using fa03_f::d;

inline constexpr std::int64_t CIV = 3, SETTLEMENT = 4, FACTION = 7, GUILD = 2, HOUSE = 8, FOUNDER = 9, ABANDONED = 7;

struct Part {
    std::int64_t role = 0, type = 0, entity = 0;
};
// A world's rows: P5-08's indexes and the tables FA-03 reads besides.
struct World {
    p508_check::World w;
    std::map<std::int64_t, std::vector<const Row*>> census;   // settlement -> rows ascending year
    std::map<std::int64_t, const Row*> race, gkind;
    std::map<std::int64_t, std::vector<Part>> parts;          // event -> participants with their types
    std::vector<const Row*> rel;                              // every relation row, key order
    std::uint64_t seed = 0;

    [[nodiscard]] std::int64_t E() const { return w.end_year; }
    [[nodiscard]] std::string key(std::int64_t e) const { return w.kind_of(e); }
    [[nodiscard]] std::int64_t one(std::int64_t e, const std::string& r) const { return w.one(e, r); }
    [[nodiscard]] std::int64_t val(std::int64_t e, const std::string& k) const { return w.val(e, k).value_or(-1); }
    [[nodiscard]] bool has_role(std::int64_t e, const std::string& r) const { return !w.role(e, r).empty(); }
    [[nodiscard]] std::int64_t year(std::int64_t e) const { return w.year(e); }
    [[nodiscard]] std::vector<std::int64_t> causes(std::int64_t e) const {
        const auto it = w.ev.find(e);
        return it == w.ev.end() ? std::vector<std::int64_t>{} : it->second.causes;
    }
    [[nodiscard]] std::vector<std::int64_t> of(const std::string& k) const { return w.of(k); }
    [[nodiscard]] std::vector<std::int64_t> guild_events() const {
        std::vector<std::int64_t> out;
        for (const auto& [id, k] : fa03api::new_kinds()) {
            (void)id;
            for (const std::int64_t e : of(k)) out.push_back(e);
        }
        std::sort(out.begin(), out.end());
        return out;
    }
    [[nodiscard]] bool names(std::int64_t e, std::int64_t entity, std::int64_t type = SETTLEMENT) const {
        const auto it = parts.find(e);
        if (it == parts.end()) return false;
        return std::any_of(it->second.begin(), it->second.end(),
                           [&](const Part& p) { return p.type == type && p.entity == entity; });
    }
    [[nodiscard]] std::vector<const Row*> chapters() const {
        std::vector<const Row*> out;
        for (const Row* q : rel) {   // FA-04 13.2: the guilds' rows only (an order's chapter row is O5's)
            if (S(*q, 4) != "chapter") continue;
            const auto f = w.faction.find(I(*q, 1));
            if (I(*q, 0) == FACTION && f != w.faction.end() && I(*f->second, 2) == 3) continue;
            out.push_back(q);
        }
        return out;
    }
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
    // 5.1's closing event of a chapter in settlement u (G6, invariant 5; integration L-G2): e names u among its
    // participants or as its settlement, is u's ruin event, or is of a year in which u's owner changed.
    [[nodiscard]] bool closes(std::int64_t e, std::int64_t u) const {
        const auto it = w.ev.find(e);
        if (it == w.ev.end()) return false;
        const auto st = w.stl.find(u);
        if (names(e, u) || it->second.settlement == u || (st != w.stl.end() && I(*st->second, 13) == e)) return true;
        return owner_at(u, it->second.year) != owner_at(u, it->second.year - 1);
    }
    [[nodiscard]] bool owned_in(std::int64_t u, std::int64_t y, std::int64_t c) const {
        return owner_at(u, y) == c || owner_at(u, y - 1) == c;
    }
    [[nodiscard]] const Row* civ(std::int64_t c) const {
        const auto it = w.civ.find(c);
        return it == w.civ.end() ? nullptr : it->second;
    }
    [[nodiscard]] const Row* stl(std::int64_t u) const {
        const auto it = w.stl.find(u);
        return it == w.stl.end() ? nullptr : it->second;
    }
    [[nodiscard]] bool live_at_end(std::int64_t c) const { return civ(c) != nullptr && null_at(*civ(c), 8); }
    // c is live when event e is written (a realm ended later in e's year is still live at e; integration L-G7).
    [[nodiscard]] bool live_at_event(std::int64_t c, std::int64_t e) const {
        const Row* x = civ(c);
        return x != nullptr && I(*x, 7) < e && (null_at(*x, 8) || I(*x, 9) > e);
    }
    [[nodiscard]] bool live_at(std::int64_t c, std::int64_t y) const {
        const Row* x = civ(c);
        return x != nullptr && I(*x, 6) <= y && (null_at(*x, 8) || I(*x, 8) > y);
    }
    [[nodiscard]] std::int64_t civ_side(std::int64_t c) const {
        const Row* x = civ(c);
        if (x == nullptr) return 0;
        const auto r = race.find(I(*x, 2));
        return r == race.end() ? 0 : fa03_f::side_of_camp(I(*r->second, 5));
    }
    [[nodiscard]] std::set<std::int64_t> present_sides() const {
        std::set<std::int64_t> s;
        for (const auto& [id, r] : race) {
            if (I(*r, 9) == 1) s.insert(fa03_f::side_of_camp(I(*r, 5)));
        }
        return s;
    }
    [[nodiscard]] bool standing_at_end(std::int64_t u) const {
        const Row* s = stl(u);
        return s != nullptr && (I(*s, 10) == 1 || I(*s, 10) == 2);
    }
    [[nodiscard]] std::int64_t stl_owner(std::int64_t u) const { return stl(u) == nullptr ? 0 : I(*stl(u), 8); }
    [[nodiscard]] std::int64_t subkind(std::int64_t g) const {
        const auto it = w.faction.find(g);
        return it == w.faction.end() || it->second->size() <= 13U ? 0 : I(*it->second, 13);
    }
    [[nodiscard]] std::vector<const Row*> guilds() const {
        std::vector<const Row*> out;
        for (const auto& [k, f] : w.faction) {
            if (I(*f, 2) == GUILD) out.push_back(f);
        }
        return out;
    }
    [[nodiscard]] std::pair<std::int64_t, std::int64_t> Kp(std::int64_t g) const {
        const auto k = gkind.find(subkind(g));
        return fa03_f::effective_side(k == gkind.end() ? 0 : I(*k->second, 4), present_sides());
    }
    [[nodiscard]] bool quiet(std::int64_t e) const { return w.quiet(e); }
    [[nodiscard]] std::int64_t phase_end(std::int64_t e) const {
        const auto it = w.ev.find(e);
        if (it == w.ev.end()) return 0;
        const auto p = w.phase.find(it->second.phase);
        return p == w.phase.end() ? it->second.year : I(*p->second, 4);
    }
    [[nodiscard]] std::int64_t ev_settlement(std::int64_t e) const {
        const auto it = w.ev.find(e);
        return it == w.ev.end() ? 0 : it->second.settlement;
    }
    [[nodiscard]] std::int64_t guild_of_site(std::int64_t sid) const {
        const auto it = w.site.find(sid);
        return it == w.site.end() ? 0 : one(I(*it->second, 10), "guild");
    }
};

inline bool open(const Row& q) { return null_at(q, 6); }
// FA-03a: the world's catalogue is 0.38.0's (kind 132 has the value `occasion`): the checks below take the 0.38.0
// branches (G10 how 5, G11 towns, G13, the record year, the drive per million, the returns, report v19's stats).
inline bool rows_038(const World& w) {
    const auto it = w.w.value_seq.find(132);
    return it != w.w.value_seq.end() && it->second.count("occasion") != 0U;
}
inline bool in_force_event(const Row& q, std::int64_t x) { return I(q, 7) < x && (I(q, 8) == 0 || I(q, 8) > x); }

inline World rows_of(const std::string& path) {
    World x;
    const db::WorldReader r = chrono_test::open_world(path);
    x.w = p508_check::world_of_file(r);
    for (const char* name : {"settlement_census", "guild_kind"}) {
        auto rows = r.table_rows(name);
        REQUIRE_MESSAGE(rows.ok(), "cannot read table " << name);
        x.w.t[name] = std::move(rows).value();
    }
    for (const Row& q : x.w.t["settlement_census"]) x.census[I(q, 0)].push_back(&q);
    for (auto& [u, v] : x.census) {
        std::stable_sort(v.begin(), v.end(), [](const Row* a, const Row* b) { return I(*a, 1) < I(*b, 1); });
    }
    for (const Row& q : x.w.t["race"]) x.race[I(q, 0)] = &q;
    for (const Row& q : x.w.t["guild_kind"]) x.gkind[I(q, 0)] = &q;
    for (const Row& p : x.w.t["event_participant"]) x.parts[I(p, 0)].push_back(Part{I(p, 2), I(p, 3), I(p, 4)});
    for (const Row& q : x.w.t["relation"]) x.rel.push_back(&q);
    std::stable_sort(x.rel.begin(), x.rel.end(), [](const Row* a, const Row* b) {
        return std::make_tuple(I(*a, 0), I(*a, 1), I(*a, 2), I(*a, 3), S(*a, 4), I(*a, 5)) <
               std::make_tuple(I(*b, 0), I(*b, 1), I(*b, 2), I(*b, 3), S(*b, 4), I(*b, 5));
    });
    x.seed = std::stoull(r.meta("seed").value_or("0"));
    return x;
}

inline std::string rel_at(const Row& q) {
    return "corrupt table 'relation': row (" + d(I(q, 0)) + ", " + d(I(q, 1)) + ", " + d(I(q, 2)) + ", " + d(I(q, 3)) +
           ", " + S(q, 4) + ", " + d(I(q, 5)) + "): ";
}
inline std::string ev_at(std::int64_t e) { return "corrupt table 'event': row " + d(e) + ": "; }
inline std::string row_at(const std::string& t, std::int64_t i) { return "corrupt table '" + t + "': row " + d(i) + ": "; }
inline bool fit_role_ok(std::int64_t fit, std::int64_t role) {
    static const std::map<std::int64_t, std::vector<std::int64_t>> m = {{0, {3}}, {1, {4}}, {2, {5}},    {3, {2}},
                                                                        {4, {2, 3, 4}}, {5, {4}}, {6, {3}}, {7, {3, 4}},
                                                                        {8, {9}}};
    const auto it = m.find(fit);
    return it != m.end() && std::find(it->second.begin(), it->second.end(), role) != it->second.end();
}

// FA-03a G13 (reading R-T1): the classes of 132 e's causes of a class kind naming its civilization in the class's role,
// of a year not after e's.
inline std::vector<std::int64_t> occasion_classes(const World& w, std::int64_t e) {
    std::vector<std::int64_t> out;
    const std::int64_t c = w.one(e, "civilization"), y = w.year(e);
    for (const std::int64_t x : w.causes(e)) {
        const fa03_f::OccKind* k = fa03_f::occ_kind(w.key(x));
        if (k == nullptr || w.w.ev.count(x) == 0U || w.year(x) > y) continue;
        bool names = false;
        for (const std::string& r : k->roles) {
            const auto ids = w.w.role(x, r);
            names = names || std::find(ids.begin(), ids.end(), c) != ids.end();
        }
        if (names) out.push_back(k->cls);
    }
    return out;
}

// 12.2 G1 to G12, every message in full, in the spec's order; `first`: only the first.
inline std::vector<std::string> reader_problems(const World& w, bool first = false) {
    std::vector<std::string> out;
    const auto done = [&]() { return first && !out.empty(); };
    std::int64_t i = 0;
    for (const auto& [k, r] : w.gkind) {   // G1
        ++i;
        if (!(k == i && k <= 6 && I(*r, 4) >= 0 && I(*r, 4) <= 2 && I(*r, 5) >= 0 && I(*r, 5) <= 1 && I(*r, 6) >= 1 &&
              I(*r, 6) <= 5)) {
            out.push_back(row_at("guild_kind", k) + "guild_kind row " + d(k) + " is not an echo of the data");
            if (done()) return {out[0]};
        }
    }
    std::set<std::int64_t> seen_sub;
    for (const auto& [k, f] : w.w.faction) {   // G2, G3
        const std::int64_t kind = I(*f, 2), sub = w.subkind(k);
        if (kind == GUILD) {
            const std::int64_t fe = I(*f, 8);
            const auto seat = w.w.site.find(I(*f, 6));
            const bool ok = w.gkind.count(sub) != 0U && I(*f, 4) == 0 && w.w.figure.count(I(*f, 5)) != 0U &&
                            seat != w.w.site.end() && I(*seat->second, 2) == HOUSE && I(*seat->second, 10) == fe &&
                            w.key(fe) == "guild_founded" && w.one(fe, "guild") == k && w.year(fe) == I(*f, 7) &&
                            I(*f, 12) == 1 && I(*f, 11) == 0 && null_at(*f, 9) && I(*f, 10) == 0;
            if (!ok) out.push_back(row_at("faction", k) + "guild fa" + d(k) + " columns do not fit its founding");
            if (seen_sub.count(sub) != 0U) {
                out.push_back(row_at("faction", k) + "faction fa" + d(k) + " kind " + d(kind) + " subkind " + d(sub) +
                              " is not allowed");
            }
            seen_sub.insert(sub);
        } else if (!(kind == 1 && sub == 0) && kind != 3) {   // FA-04 13.2: G3 amended, an order (kind 3) is O1's
            out.push_back(row_at("faction", k) + "faction fa" + d(k) + " kind " + d(kind) + " subkind " + d(sub) +
                          " is not allowed");
        }
        if (done()) return {out[0]};
    }
    const auto ch = w.chapters();
    for (const Row* qp : ch) {   // G4 to G6
        const Row& q = *qp;
        const std::int64_t a = I(q, 1), b = I(q, 3), s = I(q, 7);
        const auto fa = w.w.faction.find(a);
        if (I(q, 0) == FACTION && fa != w.w.faction.end() && I(*fa->second, 2) == 3) continue;   // FA-04 13.2: O5's
        const std::string sk = w.key(s);
        const bool ok = I(q, 0) == FACTION && fa != w.w.faction.end() && I(*fa->second, 2) == GUILD &&
                        I(q, 2) == SETTLEMENT &&
                        (sk == "guild_founded" || sk == "chapter_opened" || sk == "guild_house_moved") &&
                        w.one(s, "guild") == a && w.one(s, "settlement") == b && w.year(s) == I(q, 5) &&
                        (sk != "guild_house_moved" || w.val(s, "opened") == 1);
        if (!ok) out.push_back(rel_at(q) + "chapter since_event " + d(s) + " does not open it");
        for (const Row* o : ch) {
            if (o == qp || I(*o, 1) != a || I(*o, 3) != b) continue;
            if (std::make_pair(I(*o, 5), I(*o, 7)) >= std::make_pair(I(q, 5), I(q, 7))) continue;
            if (open(*o) || I(*o, 6) > I(q, 5)) {
                out.push_back(rel_at(q) + "chapter rows overlap for fa" + d(a) + " in s" + d(b) + " in " + d(I(q, 5)));
                break;
            }
        }
        if (!open(q)) {
            const std::int64_t u = I(q, 8);
            const bool ok6 = (w.key(u) != "guild_driven_out" && w.closes(u, b)) ||
                             (w.key(u) == "guild_driven_out" && w.one(u, "guild") == a &&
                                               w.owned_in(b, w.year(u), w.one(u, "civilization")));
            if (!ok6) out.push_back(rel_at(q) + "chapter until_event " + d(u) + " does not close it");
        }
        if (done()) return {out[0]};
    }
    for (const auto& [sid, sp] : w.w.site) {   // G7
        const Row& st = *sp;
        if (I(st, 2) != HOUSE) continue;
        const std::int64_t oe = I(st, 10);
        bool ok = (w.key(oe) == "guild_founded" || w.key(oe) == "guild_house_moved") && w.one(oe, "site") == sid &&
                  I(st, 6) == w.ev_settlement(oe);
        if (I(st, 13) == 0) {
            ok = ok && null_at(st, 11);
        } else if (I(st, 13) == ABANDONED) {
            const std::int64_t ue = I(st, 12);
            ok = ok && w.key(ue) == "guild_house_moved" && w.one(ue, "former") == sid && !null_at(st, 11) &&
                 I(st, 11) == w.year(ue);
        } else {
            ok = false;
        }
        if (!ok) {
            out.push_back(row_at("site", sid) + "guild house si" + d(sid) + " does not fit its events");
            if (done()) return {out[0]};
        }
    }
    for (const auto& [fid, fr] : w.w.figure) {   // G8
        if (I(*fr, 3) != FOUNDER) continue;
        const std::int64_t se = I(*fr, 9);
        if (!(w.key(se) == "guild_founded" && w.one(se, "founder") == fid && w.val(se, "fit") == 8)) {
            out.push_back(row_at("figure", fid) + "founder f" + d(fid) + " was not recorded by its founding");
            if (done()) return {out[0]};
        }
    }
    const bool v038 = rows_038(w);
    std::set<std::int64_t> returned;   // FA-03a G10: the 134s a 133 how 5 cited
    for (const std::int64_t e : w.guild_events()) {   // G9 to G12
        const std::string k = w.key(e);
        std::vector<const Row*> opened, closed;
        for (const Row* q : ch) {
            if (I(*q, 7) == e) opened.push_back(q);
            if (!open(*q) && I(*q, 8) == e) closed.push_back(q);
        }
        if (k == "guild_founded") {
            const std::int64_t g = w.one(e, "guild"), f = w.one(e, "founder"), fit = w.val(e, "fit");
            const auto fa = w.w.faction.find(g);
            const auto fr = w.w.figure.find(f);
            const bool ok = opened.size() == 1U && I(*opened[0], 1) == g && I(*opened[0], 3) == w.one(e, "settlement") &&
                            fa != w.w.faction.end() && I(*fa->second, 5) == f && fr != w.w.figure.end() &&
                            fit_role_ok(fit, I(*fr->second, 3)) && w.val(e, "guild_kind") == w.subkind(g);
            if (!ok) out.push_back(ev_at(e) + "guild_founded e" + d(e) + " and its guild disagree");
        } else if (k == "chapter_opened") {
            const std::int64_t how = w.val(e, "how"), link = w.val(e, "link");
            bool ok = opened.size() == 1U && I(*opened[0], 1) == w.one(e, "guild") &&
                      I(*opened[0], 3) == w.one(e, "settlement") && w.has_role(e, "from") == (how == 1) &&
                      (link == 0) == (how != 1);
            if (ok && how == 5) {   // FA-03a 5 G10
                const auto cs = w.causes(e);
                const std::int64_t x = cs.size() == 1U ? cs[0] : 0;
                ok = cs.size() == 1U && w.key(x) == "guild_driven_out" && w.year(x) < w.year(e) &&
                     w.one(x, "guild") == w.one(e, "guild") && w.one(x, "civilization") == w.one(e, "civilization") &&
                     returned.count(x) == 0U;
                returned.insert(x);
            }
            if (!ok) out.push_back(ev_at(e) + "chapter_opened e" + d(e) + " and its row disagree");
        } else if (k == "guild_driven_out") {
            const std::int64_t g = w.one(e, "guild"), c = w.one(e, "civilization"), y = w.year(e);
            bool ok = static_cast<std::int64_t>(closed.size()) == w.val(e, "chapters");
            for (const Row* q : closed) ok = ok && I(*q, 1) == g && w.owned_in(I(*q, 3), y, c);
            if (ok && v038) {   // FA-03a 5 G11: its settlements are the closed rows', ascending
                std::vector<std::int64_t> us;
                for (const Row* q : closed) us.push_back(I(*q, 3));
                std::sort(us.begin(), us.end());
                ok = w.w.role(e, "settlement") == us;
            }
            if (!ok) out.push_back(ev_at(e) + "guild_driven_out e" + d(e) + " and its rows disagree");
        } else if (k == "guild_house_moved") {
            const auto st = w.w.site.find(w.one(e, "site"));
            const auto fs = w.w.site.find(w.one(e, "former"));
            const bool ok = st != w.w.site.end() && I(*st->second, 2) == HOUSE && I(*st->second, 10) == e &&
                            I(*st->second, 6) == w.one(e, "settlement") && fs != w.w.site.end() &&
                            I(*fs->second, 13) == ABANDONED && I(*fs->second, 12) == e &&
                            (w.val(e, "opened") == 1) == (opened.size() == 1U) && opened.size() <= 1U;
            if (!ok) out.push_back(ev_at(e) + "guild_house_moved e" + d(e) + " and its houses disagree");
        }
        if (done()) return {out[0]};
    }
    if (v038) {   // FA-03a 5 G13: after G12, every 132 in event id order
        for (const std::int64_t e : w.of("guild_founded")) {
            const std::int64_t o = w.val(e, "occasion"), b = w.val(e, "band"), s = w.val(e, "guild_kind");
            const auto gk = w.gkind.find(s);
            if (!fa03_f::g13_ok(o, b, w.val(e, "fit"), s, gk == w.gkind.end() ? -1 : I(*gk->second, 4),
                                occasion_classes(w, e))) {
                out.push_back(ev_at(e) + "guild_founded e" + d(e) + " occasion " + d(o) + " band " + d(b) +
                              " and its causes disagree");
                if (done()) return {out[0]};
            }
        }
    }
    return out;
}

// What the invariants read: history.guilds and the definitions' windows (order -> (open, late)).
struct Limits {
    fa03api::Tuning t;
    std::map<std::int64_t, std::pair<std::int64_t, std::int64_t>> win;
    std::map<std::int64_t, std::vector<std::string>> founders;   // order -> founder words (10.2)
    std::map<std::int64_t, std::vector<std::string>> occasions;  // FA-03a 3.2: order -> occasion words
    // FA-03a 1.2: the record year of kind s in a world of seed `seed` and end E (Y_late when the fields are 0)
    [[nodiscard]] std::int64_t rec_year(std::uint64_t seed, std::int64_t s, std::int64_t E) const {
        const auto it = win.find(s);
        if (it == win.end()) return 0;
        const auto [yo, yl] = fa03_f::windows(E, it->second.first, it->second.second);
        const auto f = [&](const char* k) { const auto x = t.i.find(k); return x == t.i.end() ? std::int64_t{0} : x->second; };
        return fa03_f::record_year(yo, yl, f("record_span_permille"), f("record_margin_years"),
                                   fa03_f::D(seed, "hist.guilds.record_year", yo, s, 0, 0)).rec;
    }
};
inline Limits limits_of(const worldgen::data::ContentSet& c) {
    Limits l;
    l.t = fa03api::tuning_of(c);
    l.win = fa03api::windows_of(c);
    for (const auto& g : fa03api::guild_defs()) l.founders[g.order] = g.founders;
    for (const auto& [order, ws] : fa03api::founders_of(c)) l.founders[order] = ws;   // the content's own (part 3)
    // FA-03a 3.1, 3.2: the new fields (absent: 0) and each definition's occasions
    for (const char* k : {"drive_ppm", "record_span_permille", "record_margin_years", "occasion_years", "return_permille"}) {
        l.t.i[k] = p508api::tuning_or(c, "guilds", k, 0);
    }
    for (const worldgen::data::KindContent& k : c.kinds) {
        if (k.kind != "guild") continue;
        for (const worldgen::data::Definition& def : k.definitions) {
            std::vector<std::string> ws;
            if (const worldgen::data::Value* v = def.record.find("occasions"); v != nullptr) {
                for (const worldgen::data::Value& x : v->as_array()) ws.push_back(x.as_string());
            }
            l.occasions[def.record.get_int("order")] = ws;
        }
    }
    return l;
}
inline bool barred(const World& w, const Limits& l, std::int64_t g, std::int64_t c, std::int64_t y) {
    for (const std::int64_t e : w.of("guild_driven_out")) {
        if (w.one(e, "guild") == g && w.one(e, "civilization") == c && w.year(e) <= y &&
            y < w.year(e) + l.t.at("return_years")) {
            return true;
        }
    }
    return false;
}

// 15: the invariants rows show (the reference's violations(), same texts).
inline std::vector<std::string> violations(const World& w, const Limits& l) {
    std::vector<std::string> out;
    const std::int64_t E = w.E();
    const auto gs = w.guilds();
    const auto ch = w.chapters();
    if (l.t.at("enabled") == 0) {
        bool any = !gs.empty() || !ch.empty() || !w.guild_events().empty();
        for (const auto& [sid, sp] : w.w.site) any = any || I(*sp, 2) == HOUSE;
        if (any) out.push_back("12: enabled 0 and guild rows or events written");
        return out;
    }
    std::vector<std::int64_t> subs;
    for (const Row* f : gs) subs.push_back(w.subkind(I(*f, 0)));
    std::sort(subs.begin(), subs.end());
    if (subs != std::vector<std::int64_t>{1, 2, 3, 4, 5, 6}) out.push_back("1: guild subkinds are " + fa03_f::j(subs));
    for (const Row* f : gs) {
        const std::int64_t g = I(*f, 0), fe = I(*f, 8);
        if (!(w.key(fe) == "guild_founded" && w.year(fe) < E && w.one(fe, "founder") == I(*f, 5))) {
            out.push_back("1: fa" + d(g) + " not founded before E by a 132 naming its founder");
        }
        const std::int64_t Kp = w.Kp(g).first;
        std::set<std::int64_t> good;
        for (const Row* q : ch) {
            if (I(*q, 1) != g || !open(*q)) continue;
            const std::int64_t u = I(*q, 3), o = w.stl_owner(u);
            if (w.standing_at_end(u) && w.live_at_end(o) && fa03_f::of_side(Kp, w.civ_side(o))) good.insert(u);
        }
        if (good.empty()) {
            out.push_back("1: fa" + d(g) + " has no open chapter at E in a standing settlement of a live realm of its side");
        }
        std::vector<std::int64_t> houses;
        for (const auto& [sid, sp] : w.w.site) {
            if (I(*sp, 2) == HOUSE && w.guild_of_site(sid) == g && null_at(*sp, 11)) houses.push_back(sid);
        }
        if (houses.size() != 1U) {
            out.push_back("1, 6: fa" + d(g) + " has " + d(static_cast<std::int64_t>(houses.size())) + " open houses at E");
        } else if (good.count(I(*w.w.site.at(houses[0]), 6)) == 0U) {
            out.push_back("1: fa" + d(g) + "'s open house si" + d(houses[0]) + " is not in one of its chapters at E");
        }
        if (I(*f, 12) != 1 || I(*f, 11) != 0) {
            out.push_back("8: fa" + d(g) + " status " + d(I(*f, 12)) + " ending " + d(I(*f, 11)));
        }
    }
    for (const auto& [c, cr] : w.w.civ) {   // 2
        const std::int64_t u = I(*cr, 5);
        if (!(w.live_at_end(c) && w.standing_at_end(u)) || I(*cr, 6) >= E - 1) continue;
        // lead ruling (integration part 2): a capital not visible at E - 1 (created in the last step) is exempt
        if (const auto su = w.w.stl.find(u); su != w.w.stl.end() && I(*su->second, 6) >= E - 1) continue;
        std::set<std::int64_t> held;
        for (const Row* q : ch) {
            if (I(*q, 3) == u && open(*q)) held.insert(I(*q, 1));
        }
        for (const Row* f : gs) {
            const std::int64_t g = I(*f, 0), s = w.subkind(g);
            const auto [Kp, ren] = w.Kp(g);
            const bool need = s == 5 || s == 6 || (ren == 0 && Kp == w.civ_side(c));
            if (need && held.count(g) == 0U && !barred(w, l, g, c, E - 1)) {
                out.push_back("2: capital s" + d(u) + " of c" + d(c) + " holds no chapter of fa" + d(g) + " at E");
            }
        }
    }
    std::map<std::int64_t, std::int64_t> founded_by;   // 3
    for (const std::int64_t e : w.of("guild_founded")) {
        const std::int64_t g = w.one(e, "guild"), f = w.one(e, "founder"), s = w.val(e, "guild_kind"),
                           fit = w.val(e, "fit");
        ++founded_by[f];
        const auto win = l.win.find(s);
        if (win != l.win.end()) {
            const auto [yo, yl] = fa03_f::windows(E, win->second.first, win->second.second);
            if (w.year(e) < yo) {
                out.push_back("3: e" + d(e) + " founds fa" + d(g) + " in " + d(w.year(e)) + ", before Y_open " + d(yo));
            }
            const auto& fw = l.founders.at(s);
            if (fit != 8 && std::find(fw.begin(), fw.end(), fa03api::fit_keys().at(static_cast<std::size_t>(fit))) ==
                                fw.end()) {
                out.push_back("3: e" + d(e) + " fit " + fa03api::fit_keys().at(static_cast<std::size_t>(fit)) +
                              " is not a founder kind of " + fa03api::guild_defs().at(static_cast<std::size_t>(s - 1)).key);
            }
            const std::int64_t yr = rows_038(w) ? l.rec_year(w.seed, s, E) : yl;   // FA-03a 1.2
            if (fit == 8 && w.year(e) < yr) out.push_back("3: e" + d(e) + " a founder of record before Y_late " + d(yr));
        }
        const auto [Kp, ren] = w.Kp(g);
        if (w.val(e, "renegade") != ren) {
            out.push_back("3: e" + d(e) + " renegade " + d(w.val(e, "renegade")) + ", K' gives " + d(ren));
        }
        const std::int64_t c = w.one(e, "civilization"), u = w.one(e, "settlement");
        if (!fa03_f::of_side(Kp, w.civ_side(c))) out.push_back("3, 4.2: e" + d(e) + " founding realm c" + d(c) + " is not of the side");
        if (w.census.count(u) != 0U && !w.owned_in(u, w.year(e), c)) {
            out.push_back("4.2: e" + d(e) + " place s" + d(u) + " is not c" + d(c) + "'s");
        }
        const auto fr = w.w.figure.find(f);
        if ((fr != w.w.figure.end() && I(*fr->second, 3) == FOUNDER) != (fit == 8)) {
            out.push_back("3: e" + d(e) + " founder of record exactly for fit 8");
        }
        if (w.val(e, "telling") != fa03_f::telling_founded(g)) out.push_back("11.1: e" + d(e) + " telling");
    }
    for (const auto& [f, n] : founded_by) {
        if (n > 1) out.push_back("3: f" + d(f) + " founds " + d(n) + " guilds");
    }
    std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t> per_step;   // 4
    for (const std::int64_t e : w.of("chapter_opened")) {
        const std::int64_t g = w.one(e, "guild"), c = w.one(e, "civilization"), u = w.one(e, "settlement"),
                           y = w.year(e), how = w.val(e, "how");
        if (!w.owned_in(u, y, c)) out.push_back("5.5: e" + d(e) + " civilization c" + d(c) + " does not own s" + d(u));
        if (how == 1 || how == 2) ++per_step[{g, y}];
        if (barred(w, l, g, c, y)) out.push_back("7: e" + d(e) + " opens fa" + d(g) + " in barred c" + d(c));
        const auto [Kp, ren] = w.Kp(g);
        if (Kp != 0 && w.civ_side(c) != Kp) {
            out.push_back("4: e" + d(e) + " opens sided fa" + d(g) + " in c" + d(c) + " of the other side");
        }
        if (w.val(e, "telling") != fa03_f::telling_chapter(g, u)) out.push_back("11.1: e" + d(e) + " telling");
        const auto cs = w.causes(e);
        if (how == 0 || how == 3) {
            bool ok = false;
            for (const std::int64_t x : cs) {
                const std::string k = w.key(x);
                ok = ok || ((k == "guild_founded" || k == "chapter_opened" || k == "guild_house_moved") &&
                            w.one(x, "guild") == g);
            }
            if (!ok) out.push_back("5.2, 5.3: e" + d(e) + " cites no opening of fa" + d(g));
        }
        if (how == 2 || how == 4) {
            const auto fa = w.w.faction.find(g);
            const std::int64_t fe = fa == w.w.faction.end() ? 0 : I(*fa->second, 8);
            if (cs != std::vector<std::int64_t>{fe}) {
                out.push_back("5.4, 8: e" + d(e) + " (how " + d(how) + ") does not cite fa" + d(g) + "'s founding alone");
            }
        }
        if (how == 4) {
            if (y != E - 1) out.push_back("8: e" + d(e) + " how 4 in " + d(y) + ", not the last year");
            if (ren != 0) out.push_back("8: e" + d(e) + " how 4 for renegade fa" + d(g));
        }
        if (how == 2) {
            const auto fa = w.w.faction.find(g);
            if (fa != w.w.faction.end() && y - I(*fa->second, 7) < l.t.at("word_years")) {
                out.push_back("5.4: e" + d(e) + " by word before word_years");
            }
        }
        if (how == 1) {
            const std::int64_t frm = w.one(e, "from");
            bool had = false;
            for (const Row* q : ch) {
                had = had || (I(*q, 1) == g && I(*q, 7) < e && (I(*q, 8) == 0 || I(*q, 8) >= e) &&
                              w.owned_in(I(*q, 3), y, frm));
            }
            if (!had) out.push_back("4: e" + d(e) + " from c" + d(frm) + " held no chapter of fa" + d(g));
            const std::int64_t code = w.val(e, "link");
            std::vector<std::int64_t> lk;
            for (const std::int64_t x : cs) {
                const std::string k = w.key(x);
                if (k == "alliance_formed" || k == "trade_opened" || k == "vassal_submitted") lk.push_back(x);
            }
            const std::string want = code == 1 ? "alliance" : code == 2 ? "trade" : code == 3 ? "vassal" : "";
            bool rows = false;
            for (const Row* q : w.rel) {
                rows = rows || (!want.empty() && S(*q, 4) == want && I(*q, 0) == CIV && I(*q, 2) == CIV &&
                                std::set<std::int64_t>{I(*q, 1), I(*q, 3)} == std::set<std::int64_t>{c, frm} &&
                                in_force_event(*q, e));
            }
            if (!rows) {
                out.push_back("4: e" + d(e) + " link " + d(code) + ": no " + (want.empty() ? std::string("None") : want) +
                              " between c" + d(c) + " and c" + d(frm) + " in force");
            }
            if ((code == 2 || code == 3) && lk.empty()) out.push_back("5.4: e" + d(e) + " link " + d(code) + " cites no link event");
            if (!lk.empty() && fa03_f::link_code(w.key(lk[0])) != code) {
                out.push_back("5.4: e" + d(e) + " link " + d(code) + " but cites a " + w.key(lk[0]));
            }
        }
        if (how == 0) {
            std::int64_t n = 0;
            for (const Row* q : ch) {
                n += I(*q, 1) == g && I(*q, 7) < e && (I(*q, 8) == 0 || I(*q, 8) > e) && w.owner_at(I(*q, 3), y) == c &&
                             w.owner_at(I(*q, 3), y - 1) == c
                         ? 1
                         : 0;
            }
            if (n >= l.t.at("realm_chapters_max")) {
                out.push_back("5.3: e" + d(e) + " grows fa" + d(g) + " in c" + d(c) + " holding " + d(n) + " chapters");
            }
        }
    }
    for (const auto& [gy, n] : per_step) {
        if (n > l.t.at("spread_step_max")) {
            out.push_back("4: fa" + d(gy.first) + " opened " + d(n) + " chapters by link or word in " + d(gy.second));
        }
    }
    for (const Row* qp : ch) {   // 5
        const Row& q = *qp;
        if (!open(q)) {
            const std::int64_t u = I(q, 8);
            if (!w.closes(u, I(q, 3)) && w.key(u) != "guild_driven_out") {
                out.push_back("5: chapter fa" + d(I(q, 1)) + " s" + d(I(q, 3)) + " closed by e" + d(u));
            }
        } else {
            const std::int64_t Kp = w.Kp(I(q, 1)).first, o = w.stl_owner(I(q, 3));
            if (!w.standing_at_end(I(q, 3))) {
                out.push_back("5: chapter fa" + d(I(q, 1)) + " s" + d(I(q, 3)) + " open at E in a settlement that is not standing");
            } else if (Kp != 0 && w.civ_side(o) != Kp) {
                out.push_back("5: chapter fa" + d(I(q, 1)) + " s" + d(I(q, 3)) + " open at E under c" + d(o) + " of the other side");
            }
        }
    }
    for (const Row* f : gs) {   // 6
        const std::int64_t g = I(*f, 0);
        std::vector<const Row*> hs;
        for (const auto& [sid, sp] : w.w.site) {
            if (I(*sp, 2) == HOUSE && w.guild_of_site(sid) == g) hs.push_back(sp);
        }
        std::stable_sort(hs.begin(), hs.end(), [](const Row* a, const Row* b) { return I(*a, 10) < I(*b, 10); });
        if (!hs.empty() && I(*hs[0], 0) != I(*f, 6)) {
            out.push_back("6: fa" + d(g) + "'s first house si" + d(I(*hs[0], 0)) + " is not its seat si" + d(I(*f, 6)));
        }
        for (std::size_t k = 1; k < hs.size(); ++k) {
            if (I(*hs[k - 1], 12) != I(*hs[k], 10)) {
                out.push_back("6: fa" + d(g) + "'s house si" + d(I(*hs[k - 1], 0)) + " is not ended by the 135 that opened si" +
                              d(I(*hs[k], 0)));
            }
        }
    }
    for (const std::int64_t e : w.of("guild_house_moved")) {
        const std::int64_t g = w.one(e, "guild"), v = w.one(e, "from_settlement"), c = w.one(e, "civilization");
        const auto cs = w.causes(e);
        const Row* closed = nullptr;
        for (const Row* q : ch) {
            if (closed == nullptr && I(*q, 1) == g && I(*q, 3) == v && !open(*q) &&
                std::find(cs.begin(), cs.end(), I(*q, 8)) != cs.end() && I(*q, 8) < e) {
                closed = q;
            }
        }
        if (closed == nullptr) {
            out.push_back("6: e" + d(e) + " does not follow the closing of fa" + d(g) + "'s chapter at s" + d(v));
        } else {
            const Row* st = w.stl(v);
            const std::int64_t want = fa03_f::house_how(w.key(I(*closed, 8)), st == nullptr ? 0 : I(*st, 13), I(*closed, 8));
            if (w.val(e, "how") != want) {
                out.push_back("6: e" + d(e) + " how " + d(w.val(e, "how")) + ", its cause gives " + d(want));
            }
        }
        if (w.val(e, "opened") == 1 && barred(w, l, g, c, w.year(e))) {
            out.push_back("7: e" + d(e) + " opens fa" + d(g) + " in barred c" + d(c));
        }
        if (w.val(e, "telling") != fa03_f::telling_moved(g, w.one(e, "site"))) out.push_back("11.1: e" + d(e) + " telling");
    }
    for (const std::int64_t e : w.of("guild_driven_out")) {   // 7
        const std::int64_t g = w.one(e, "guild"), c = w.one(e, "civilization"), y = w.year(e), m = w.val(e, "motive");
        std::set<std::int64_t> reach;
        for (const Row* q : ch) {
            if (I(*q, 1) == g && I(*q, 7) < e && (I(*q, 8) == 0 || I(*q, 8) >= e)) {
                reach.insert(w.owner_at(I(*q, 3), y));
                reach.insert(w.owner_at(I(*q, 3), y - 1));
            }
        }
        reach.erase(0);
        if (reach.size() < 2U) out.push_back("7: e" + d(e) + " with |R_g| < 2");
        const auto cs = w.causes(e);
        const auto cites = [&](const char* k) {
            return std::any_of(cs.begin(), cs.end(), [&](std::int64_t x) { return w.key(x) == k; });
        };
        const std::int64_t s = w.subkind(g);
        if (m == 1 && (s == 6 || !cites("artifact_corrupted"))) {
            out.push_back("7: e" + d(e) + " motive 1 without a corruption (or the assassins)");
        }
        if (m == 2) {
            const auto fa = w.w.faction.find(g);
            const std::int64_t fc = fa == w.w.faction.end() ? 0 : I(*fa->second, 3);
            if (!(fc != c && w.live_at_event(fc, e) && cites("war_declared"))) {
                out.push_back("7: e" + d(e) + " motive 2 without a war of the founders' realm");
            }
        }
        if (m == 0 && s != 5 && s != 6) out.push_back("7: e" + d(e) + " motive 0 for a guild that is not hidden");
        if (w.val(e, "telling") != fa03_f::telling_driven(g, c)) out.push_back("11.1: e" + d(e) + " telling");
    }
    std::map<std::string, std::vector<std::string>> names;   // 9
    for (const Row* f : gs) names[S(*f, 1)].push_back("fa" + d(I(*f, 0)));
    for (const auto& [sid, sp] : w.w.site) {
        if (I(*sp, 2) == HOUSE) names[S(*sp, 1)].push_back("si" + d(sid));
    }
    std::set<std::string> others;
    for (const auto& [k, f] : w.w.faction) {
        if (I(*f, 2) != GUILD) others.insert(S(*f, 1));
    }
    for (const auto& [k, sp] : w.w.site) {
        if (I(*sp, 2) != HOUSE) others.insert(S(*sp, 1));
    }
    for (const auto& [k, x] : w.w.civ) others.insert(S(*x, 1));
    for (const auto& [k, x] : w.w.stl) others.insert(S(*x, 1));
    for (const auto& [nm, who] : names) {
        if (who.size() > 1U || others.count(nm) != 0U) out.push_back("9: name '" + nm + "' is not unique (" + fa03_f::js(who) + ")");
        if (fa03_f::repeats_word(nm)) out.push_back("9: name '" + nm + "' repeats a word");
    }
    const std::int64_t n = static_cast<std::int64_t>(w.guild_events().size());   // 10
    const fa03api::Tuning sh = fa03api::shipped_tuning();   // 15 item 10: a default world (integration L-G6)
    if (n > fa03api::GUILD_EVENTS_MAX && l.t.i == sh.i && l.t.r == sh.r) out.push_back("10: " + d(n) + " guild events");
    return out;
}

// Reading F-T1: the draw-level replay; draws checked per stream are counted into `checked`.
inline std::vector<std::string> draw_problems(const World& w, const Limits& l, std::map<std::string, std::int64_t>* checked = nullptr) {
    std::vector<std::string> out;
    const auto passes = [&](std::int64_t e, std::size_t si, std::int64_t a, std::int64_t b, std::int64_t p) {
        const fa03_f::U u = fa03_f::D(w.seed, fa03_f::stream(si), w.year(e), a, b, 0);
        if (checked != nullptr) ++(*checked)[fa03_f::stream(si)];
        if (w.quiet(e)) {
            const std::int64_t Lmax = std::max<std::int64_t>(1, w.phase_end(e) - w.year(e) + 1);
            for (std::int64_t L = 1; L <= Lmax; ++L) {
                if (fa03_f::chance_pm(u, std::min<std::int64_t>(1000, p * L))) return true;
            }
            return false;
        }
        return fa03_f::chance_pm(u, p);
    };
    for (const std::int64_t e : w.of("guild_founded")) {
        const std::int64_t s = w.val(e, "guild_kind"), fit = w.val(e, "fit");
        const auto win = l.win.find(s);
        if (win == l.win.end()) continue;
        const std::int64_t yl = rows_038(w) ? l.rec_year(w.seed, s, w.E())   // FA-03a 1.2
                                            : fa03_f::windows(w.E(), win->second.first, win->second.second).second;
        if (w.year(e) < yl && fit != 8 && !passes(e, 0, s, 0, l.t.at("found_permille"))) {
            out.push_back("replay 4.1: e" + d(e) + " (kind " + d(s) + ") founded although its draw fails");
        }
    }
    for (const std::int64_t e : w.of("chapter_opened")) {
        const std::int64_t g = w.one(e, "guild"), c = w.one(e, "civilization"), how = w.val(e, "how");
        if (how == 0 && !passes(e, 4, g, c, l.t.at("grow_permille"))) out.push_back("replay 5.3: e" + d(e) + " grown although its draw fails");
        if (how == 1 && !passes(e, 5, g, c, l.t.at("spread_permille"))) out.push_back("replay 5.4: e" + d(e) + " spread although its draw fails");
        if (how == 2 && !passes(e, 6, g, c, l.t.at("word_permille"))) out.push_back("replay 5.4: e" + d(e) + " by word although its draw fails");
        if (how == 5) {   // FA-03a 1.3: stream 152
            const fa03_f::U u = fa03_f::D(w.seed, "hist.guilds.return", w.year(e), g, c, 0);
            if (checked != nullptr) ++(*checked)["hist.guilds.return"];
            bool ok = fa03_f::chance_pm(u, l.t.at("return_permille"));
            for (std::int64_t L = 1; !ok && w.quiet(e) && L <= w.phase_end(e) - w.year(e) + 1; ++L) {
                ok = fa03_f::chance_pm(u, std::min<std::int64_t>(1000, l.t.at("return_permille") * L));
            }
            if (!ok) out.push_back("replay 1.3: e" + d(e) + " returned although its draw fails");
        }
    }
    for (const std::int64_t e : w.of("guild_driven_out")) {
        const std::int64_t g = w.one(e, "guild"), c = w.one(e, "civilization"), m = w.val(e, "motive");
        if (rows_038(w)) {   // FA-03a 1.4: per million
            const fa03_f::U u = fa03_f::D(w.seed, fa03_f::stream(7), w.year(e), g, c, 0);
            if (checked != nullptr) ++(*checked)[fa03_f::stream(7)];
            bool ok = !w.quiet(e) && fa03_f::chance_ppm(u, fa03_f::drive_ppm_p(l.t.at("drive_ppm"), l.t.motive(m), fa03_f::NONE_L));
            for (std::int64_t L = 1; !ok && w.quiet(e) && L <= w.phase_end(e) - w.year(e) + 1; ++L) {
                ok = fa03_f::chance_ppm(u, fa03_f::drive_ppm_p(l.t.at("drive_ppm"), l.t.motive(m), L));
            }
            if (!ok) out.push_back("replay 7: e" + d(e) + " driven out although its draw fails");
            continue;
        }
        const std::int64_t p = std::min<std::int64_t>(1000, std::min<std::int64_t>(1000000, l.t.at("drive_permille") * l.t.motive(m) / 1000));
        if (!passes(e, 7, g, c, p)) out.push_back("replay 7: e" + d(e) + " driven out although its draw fails");
    }
    return out;
}

// FA-03a 4.2: P_G, the pinned guild events in walk order (every 132, every 134, every 133 how 5, each guild's first
// 135), at most 12.
inline std::vector<std::int64_t> summary_pins(const World& w) {
    std::vector<std::int64_t> walk = w.of("guild_founded");
    for (const std::int64_t e : w.of("guild_driven_out")) walk.push_back(e);
    for (const std::int64_t e : w.of("chapter_opened")) {
        if (w.val(e, "how") == 5) walk.push_back(e);
    }
    for (const Row* f : w.guilds()) {
        for (const std::int64_t e : w.of("guild_house_moved")) {
            if (w.one(e, "guild") == I(*f, 0)) {
                walk.push_back(e);
                break;
            }
        }
    }
    if (walk.size() > 12U) walk.resize(12U);
    return walk;
}

// 13.1 item 7 (readings F-T10, F-T11): key -> value text, in stats_keys() order.
inline std::vector<std::pair<std::string, std::string>> stats(const World& w) {
    const std::int64_t E = w.E();
    const auto f132 = w.of("guild_founded");
    const auto f133 = w.of("chapter_opened");
    const bool v038 = rows_038(w);
    std::vector<std::int64_t> fits(9, 0), hows(v038 ? 6U : 5U, 0);
    std::int64_t ren = 0, last500 = 0;
    for (const std::int64_t e : f132) {
        ++fits.at(static_cast<std::size_t>(w.val(e, "fit")));
        ren += w.val(e, "renegade") == 1 ? 1 : 0;
        last500 += w.year(e) >= E - 500 ? 1 : 0;
    }
    for (const std::int64_t e : f133) ++hows.at(static_cast<std::size_t>(w.val(e, "how")));
    std::int64_t open_n = 0;
    std::set<std::int64_t> realms;
    const auto ch = w.chapters();
    for (const Row* q : ch) {
        if (!open(*q)) continue;
        ++open_n;
        if (w.stl(I(*q, 3)) != nullptr) realms.insert(w.stl_owner(I(*q, 3)));
    }
    std::int64_t caps = 0, held = 0;
    for (const auto& [c, cr] : w.w.civ) {
        const std::int64_t u = I(*cr, 5);
        if (!(w.live_at_end(c) && w.standing_at_end(u))) continue;
        ++caps;
        std::set<std::int64_t> at;
        for (const Row* q : ch) {
            if (open(*q) && I(*q, 3) == u) at.insert(I(*q, 1));
        }
        bool all = true;
        for (const Row* f : w.guilds()) {
            if (fa03_f::of_side(w.Kp(I(*f, 0)).first, w.civ_side(c))) all = all && at.count(I(*f, 0)) != 0U;
        }
        held += all ? 1 : 0;
    }
    const auto slash = [](const std::vector<std::int64_t>& xs) {
        std::string s;
        for (std::size_t i = 0; i < xs.size(); ++i) s += (i != 0U ? "/" : "") + std::to_string(xs[i]);
        return s;
    };
    std::vector<std::pair<std::string, std::string>> out = {{"guilds_founded", d(static_cast<std::int64_t>(f132.size()))},
            {"guilds_by_fit", slash(fits)},
            {"guilds_renegade", d(ren)},
            {"guild_founding_last_500", d(last500)},
            {"guild_chapters_opened", d(static_cast<std::int64_t>(f133.size()))},
            {"chapters_by_how", slash(hows)},
            {"guild_chapters_at_end", d(open_n)},
            {"guild_realms_at_end", d(static_cast<std::int64_t>(realms.size()))},
            {"guild_capitals_held", d(held) + "/" + d(caps)},
            {"guilds_driven_out", d(static_cast<std::int64_t>(w.of("guild_driven_out").size()))},
            {"guild_houses_moved", d(static_cast<std::int64_t>(w.of("guild_house_moved").size()))},
            {"guild_events", d(static_cast<std::int64_t>(w.guild_events().size()))}};
    if (!v038) return out;
    // FA-03a 4.5 (reading R-T8 for guild_returns_by_other)
    std::vector<std::int64_t> occ(9, 0), mot(3, 0);
    for (const std::int64_t e : f132) ++occ.at(static_cast<std::size_t>(std::max<std::int64_t>(0, w.val(e, "occasion"))));
    for (const std::int64_t e : w.of("guild_driven_out")) ++mot.at(static_cast<std::size_t>(w.val(e, "motive")));
    std::int64_t by_other = 0;
    for (const std::int64_t x : w.of("guild_driven_out")) {
        const std::int64_t g = w.one(x, "guild"), c = w.one(x, "civilization");
        std::int64_t first = 0;
        for (const Row* q : ch) {
            if (I(*q, 1) == g && I(*q, 7) > x && w.owner_at(I(*q, 3), w.year(I(*q, 7))) == c && (first == 0 || I(*q, 7) < first)) {
                first = I(*q, 7);
            }
        }
        if (first == 0) continue;
        if (w.key(first) == "guild_house_moved" ||
            (w.key(first) == "chapter_opened" && !(w.val(first, "how") == 5 && w.causes(first) == std::vector<std::int64_t>{x}))) {
            ++by_other;
        }
    }
    out.emplace_back("guild_occasions", slash(occ));
    out.emplace_back("guild_returns", d(hows.at(5)));
    out.emplace_back("guild_returns_by_other", d(by_other));
    out.emplace_back("guilds_driven_by_motive", slash(mot));
    out.emplace_back("guild_summary_pinned", d(static_cast<std::int64_t>(summary_pins(w).size())));
    return out;
}

// 13.2's reads as the reference computes them (in force: since <= Y < until).
inline std::vector<std::int64_t> chapters_at(const World& w, std::int64_t u, std::int64_t y) {
    std::set<std::int64_t> s;
    for (const Row* q : w.chapters()) {
        if (I(*q, 3) == u && I(*q, 5) <= y && (open(*q) || I(*q, 6) > y)) s.insert(I(*q, 1));
    }
    return {s.begin(), s.end()};
}
inline std::vector<std::int64_t> chapter_places_at(const World& w, std::int64_t g, std::int64_t y) {
    std::set<std::int64_t> s;
    for (const Row* q : w.chapters()) {
        if (I(*q, 1) == g && I(*q, 5) <= y && (open(*q) || I(*q, 6) > y)) s.insert(I(*q, 3));
    }
    return {s.begin(), s.end()};
}
inline std::int64_t guild_house_at(const World& w, std::int64_t g, std::int64_t y) {
    for (const auto& [sid, sp] : w.w.site) {
        if (I(*sp, 2) == HOUSE && w.guild_of_site(sid) == g && I(*sp, 9) <= y && (null_at(*sp, 11) || I(*sp, 11) > y)) {
            return sid;
        }
    }
    return 0;
}
inline std::vector<std::int64_t> guilds_at(const World& w, std::int64_t y) {
    std::vector<std::int64_t> out;
    for (const Row* f : w.guilds()) {
        if (I(*f, 7) <= y) out.push_back(I(*f, 0));
    }
    return out;
}

}  // namespace fa03_check
