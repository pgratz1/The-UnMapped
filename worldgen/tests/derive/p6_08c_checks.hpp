#pragma once

// P6-08c kit character and the faerie veil, part [C] (docs/specs/p6-08b-richer-race-kits.md r4, with the lead's rulings
// L-C1 to L-C9): the test writer's C++
// port of the reference's [C] primitives (worldgen/tests/reference/p6_08_plans_reference.py `--056`), written from the
// spec, never from the engine's code. It extends p6_08b_checks.hpp (namespace p608b_f) and uses only library API that
// exists before P6-08c (the world reader, stream_key, history::draw).
//
// r4 adds: the kit's 46 columns, the 40 [C] tuning fields and the seven [C] counters, the form column (10.2 (d)), the
// governing house (10.7.5), guild halls (10.14), shop rows (10.15), towers under L-C1 and invariants 17, 20, 22, 24 to 26.
// What is ported: the kit's columns and the new counters (12, 13), the court of 10.2 (a), the seat bands of
// 10.7.3, the L-street of 10.6, the needle cap of 10.9, the lot sizes of 10.11 with true draws of stream 172 and the
// trunk keep draws of stream 171 (the golden file's vector and 24.1 lines), the build ring of a stored plan (reading C-8),
// and the independent scans of invariants 16 to 23 (22) over a stored world, besides the [C] rules for the scans of 4, 5
// (p6_08_checks.hpp ScanRules) and 10 to 14 (p6_08b_checks.hpp Rules055).

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "p6_08b_checks.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/history/draw.hpp"

namespace p608c_f {

using namespace p608b_f;

inline constexpr const char* VERSION_C = "0.63.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)
inline constexpr I64 SCHEMA_C = 38; /* P6-09a (L-A2): schema 36 */   // P6-09 17 (P6-08d: 34)   // P6-08d 11 (P6-08a: 33)
inline constexpr const char* REPORT_HEADER_C = "# worldgen report v23";
inline constexpr I64 STREAM_COUNT_C = 172;   // 171 derive.plans.trunk, 172 derive.plans.lot (18)

// --- 12, 13: the kit's 43 columns, the 13 counters ------------------------------------------------------------------------
inline const std::vector<std::string>& new_kit_fields_c() {
    static const std::vector<std::string> n = {"terrace_mm", "gate_only_mm", "gate_only_m", "court_m2k", "court_max", "galleries", "arc",
                                               "arc_2",      "tunnel_loops", "trunk_gap_m", "trunk_m",   "tower_every", "tower_m", "grid_main",
                                               "veil_m",     "veil_welcome_m", "lot_vary",  "great",     "great_m",
                                               "gov_m",      "guild_halls",  "shops"};   // r4
    return n;
}
// r5 (10.16): the ten sliver fields, in the order of 13's table
inline const std::vector<std::string>& r5_tuning_fields_c() {
    static const std::vector<std::string> v = [] {
        std::vector<std::string> n = {"sliver_fill_permille"};
        for (const std::string& k : kinds()) n.push_back("sliver_across_" + k);
        for (const char* f : {"sliver_move_max_m", "sliver_grade_max", "sliver_old_ruins", "sliver_floor_permille"}) n.emplace_back(f);
        return n;
    }();
    return v;
}
inline const std::vector<std::string>& new_tuning_fields_c() {
    static const std::vector<std::string> n = {"terrace_max", "trunk_keep",   "shrine_m",    "sanctum_m",   "harbour_m",          "mine_m",
                                               "chapter_m",   "chapter_max",  "great_hamlet", "great_village", "great_town",       "great_city",
                                               "great_fortress", "seat_near_permille", "needle_permille", "needle_floor_m", "dwelling_floor"};
    static const std::vector<std::string> all = [] {   // r4, in the order of 13's table
        std::vector<std::string> v = n;
        for (const char* pre : {"gov_", "guild_halls_", "guild_halls_max_"}) {
            for (const std::string& k : kinds()) v.push_back(pre + k);
        }
        for (const char* f : {"guild_hall_pop", "guild_hall_m", "shop_m"}) v.emplace_back(f);
        for (const std::string& k : kinds()) v.push_back("shops_" + k);
        for (const std::string& f5 : r5_tuning_fields_c()) v.push_back(f5);   // r5 (10.16)
        return v;
    }();
    return all;
}
inline const std::vector<std::string>& kit_columns_c() {
    static const std::vector<std::string> c = [] {
        std::vector<std::string> v = kit_columns();
        for (const std::string& n : new_kit_fields_c()) v.push_back(n);
        return v;
    }();
    return c;
}
inline std::size_t kit_col_c(const std::string& name) {
    const auto& c = kit_columns_c();
    return static_cast<std::size_t>(std::find(c.begin(), c.end(), name) - c.begin());
}
inline const std::vector<std::string>& new_counters_c() {
    static const std::vector<std::string> c = {"gate_only", "needle_capped", "great_missed", "dwelling_missed", "gov_missed", "guild_hall_unplaced", "shop_missed", "needle_undone",
                                               "sliver_moved", "sliver_steep", "sliver_ruin", "sliver_forced", "sliver_failed"};   // r5
    return c;
}
inline const std::vector<std::string>& counters_c() {
    static const std::vector<std::string> c = [] {
        std::vector<std::string> v = counters();
        for (const std::string& n : new_counters_c()) v.push_back(n);
        return v;
    }();
    return c;
}
inline const std::vector<std::string>& great_words_c() {   // 10.7.4: g = 1 .. 6
    static const std::vector<std::string> w = {"keep", "great hall", "high house", "moot tree", "great burrow", "chieftain's hall"};
    return w;
}
inline const std::vector<std::string>& landmark_words_c() {   // uses 24 to 32 (r4: 31, 32)
    static const std::vector<std::string> w = {"shrine",       "sanctum",        "harbour house",   "old seat", "mine head",
                                               "chapter house", "great building", "governing house", "guild hall"};
    return w;
}
inline const std::vector<std::string>& gov_words_c() {   // r4 10.7.5: g = 1 .. 6
    static const std::vector<std::string> w = {"reeve's hall", "thane's hall", "warden's house", "elder's bower", "boss's den", "war chief's lodge"};
    return w;
}
inline const std::vector<std::string>& form_words_c() {   // r4 10.2 (d): 1, 2
    static const std::vector<std::string> w = {"hill", "mountain"};
    return w;
}
// r4 10.14: the number of guild halls, no draw.
inline I64 n_guild_halls(I64 kit_gh, I64 gh_kind, I64 gh_max, I64 P, I64 pop) { return kit_gh == 0 ? 0 : std::min(gh_max, gh_kind + P / pop); }

// --- the golden files ---------------------------------------------------------------------------------------------------
inline std::vector<std::string> golden_lines_c() {
    std::vector<std::string> L;
    for (const std::string& l : file_lines(source_path("worldgen/tests/golden/p6-08c-plans.txt"))) {
        if (!l.empty() && l[0] != '#') L.push_back(l);
    }
    return L;
}
inline std::vector<std::string> golden_c(const std::string& prefix) {
    static const std::vector<std::string> all = golden_lines_c();
    std::vector<std::string> out;
    for (const std::string& l : all) {
        if (l.rfind(prefix, 0) == 0) out.push_back(l);
    }
    return out;
}
inline std::vector<std::string> identity_lines_c() {
    std::vector<std::string> L;
    for (const std::string& l : file_lines(source_path("worldgen/tests/golden/p6-08c-identity.txt"))) {
        if (!l.empty() && l[0] != '#') L.push_back(l);
    }
    return L;
}

// --- 10.2 (a), 10.7.3, 10.6, 10.9, 10.11 ------------------------------------------------------------------------------------
inline I64 court_a_s(I64 P, I64 R, I64 m2k, I64 above, I64 cmax) {
    if (above >= 1000 || m2k == 0) return above;
    const I64 Rc = isqrt(P * m2k / 3142);
    return std::min(std::max(Rc * 1000 / std::max<I64>(R, 1), above), cmax);
}
inline I64 band_of(Pt S, Pt C, I64 n, I64 R, bool square_front) {
    if (n == 0 || square_front) return 0;
    return norm2(sub(S, C)) * 1000000 <= (n * R) * (n * R) ? 1 : 2;
}
inline I64 dot_dir(Pt v, I64 a) { return v.first * DX[static_cast<std::size_t>(a)] + v.second * DY[static_cast<std::size_t>(a)]; }
inline std::pair<I64, I64> l_street_dirs(Pt G, Pt C, I64 k0) {
    const Pt v = sub(C, G);
    I64 a1 = ((k0 % 16) + 16) % 16;
    for (I64 i = 1; i < 4; ++i) {
        const I64 a = (k0 + 4 * i) % 16;
        if (dot_dir(v, a) > dot_dir(v, a1)) a1 = a;
    }
    const I64 b1 = (a1 + 4) % 16, b2 = (a1 + 12) % 16;
    return {a1, dot_dir(v, b2) > dot_dir(v, b1) ? b2 : b1};
}
inline std::vector<Pt> l_street(Pt G, Pt C, I64 k0) {
    const I64 a1 = l_street_dirs(G, C, k0).first;
    const Pt Q = add(G, off(rnd(dot_dir(sub(C, G), a1), 1024), a1));
    std::vector<Pt> pts = {G};
    if (Q != G && Q != C) pts.push_back(Q);
    if (C != G) pts.push_back(C);
    return pts;
}
inline std::pair<I64, std::vector<I64>> needle_cap(std::vector<I64> r, I64 permille, I64 floor_m) {
    std::vector<I64> s = r;
    std::sort(s.begin(), s.end());
    const I64 cap = std::max(s[7] * permille / 1000, floor_m) / 2 * 2;
    for (I64& x : r) x = std::min(x, cap);
    return {cap, r};
}
inline std::pair<I64, I64> vary_sizes(std::uint64_t x, I64 lw, I64 ld, I64 v) {
    const auto m = static_cast<std::uint64_t>(2 * v + 1);
    return {std::max<I64>(4, lw + static_cast<I64>(x % m) - v), std::max<I64>(4, ld + static_cast<I64>((x / m) % m) - v)};
}
inline std::uint64_t lot_draw(std::uint64_t seed, std::uint64_t s, std::uint64_t p, std::uint64_t c, std::uint64_t side) {
    return worldgen::history::draw(worldgen::stream_key(seed, "derive.plans.lot"), s, p, c, side);
}
inline std::uint64_t trunk_draw(std::uint64_t seed, std::uint64_t s, std::uint64_t j, std::uint64_t i) {
    return worldgen::history::draw(worldgen::stream_key(seed, "derive.plans.trunk"), s, j, i, 0);
}

// The golden file's vector lines (the reference's vector_lines_056 without the kit and word lines, which name the API).
inline std::string ints_join(const std::vector<I64>& v) {
    std::string s;
    for (std::size_t i = 0; i < v.size(); ++i) s += (i ? "," : "") + d(v[i]);
    return s;
}
inline std::string u64s(std::uint64_t x) { return std::to_string(x); }
inline std::vector<std::string> vector_lines_c() {
    std::vector<std::string> L;
    struct Ct {
        I64 P, R, m2k, above, cmax;
    };
    for (const Ct& c : std::vector<Ct>{{5770, 50, 340, 300, 700}, {100, 50, 340, 300, 700}, {200000, 50, 340, 300, 700}, {5770, 0, 340, 300, 700},
                                       {5770, 50, 0, 300, 700},   {4000, 40, 340, 300, 700}, {0, 30, 340, 300, 700},     {5770, 50, 340, 1000, 950}}) {
        const I64 a = court_a_s(c.P, c.R, c.m2k, c.above, c.cmax);
        L.push_back("court P " + d(c.P) + " R " + d(c.R) + " m2k " + d(c.m2k) + " above " + d(c.above) + " max " + d(c.cmax) + " a_s " + d(a) + " b52 " +
                    d((52 * a / 1000) / 2 * 2 - 4));
    }
    struct Bd {
        Pt S;
        I64 n, R;
        bool sq;
    };
    for (const Bd& b : std::vector<Bd>{{{0, 0}, 400, 50, false},  {{20, 0}, 400, 50, false},  {{21, 0}, 400, 50, false},
                                       {{12, 16}, 400, 50, false}, {{30, 0}, 400, 50, true},   {{30, 0}, 0, 50, false},
                                       {{14, 15}, 400, 50, false}, {{0, 40}, 1000, 40, false}, {{0, 41}, 1000, 40, false}})
        L.push_back("band " + pt_text(b.S) + " n " + d(b.n) + " R " + d(b.R) + " square " + d(b.sq ? 1 : 0) + " band " + d(band_of(b.S, {0, 0}, b.n, b.R, b.sq)));
    struct Ls {
        Pt G, C;
        I64 k0;
    };
    for (const Ls& x : std::vector<Ls>{{{30, -40}, {0, 0}, 0}, {{40, 0}, {0, 0}, 0}, {{30, 30}, {0, 0}, 0}, {{-25, 10}, {0, 0}, 4},
                                       {{17, -33}, {2, 1}, 2}, {{0, 0}, {0, 0}, 0},  {{0, -24}, {0, 0}, 0}}) {
        const auto [a1, a2] = l_street_dirs(x.G, x.C, x.k0);
        L.push_back("lstreet G " + pt_text(x.G) + " C " + pt_text(x.C) + " k0 " + d(x.k0) + " a1 " + d(a1) + " a2 " + d(a2) + " pts " + pts_join(l_street(x.G, x.C, x.k0)));
    }
    struct Nd {
        std::vector<I64> r;
        I64 pm, fl;
    };
    for (const Nd& x : std::vector<Nd>{{{40, 40, 40, 40, 40, 40, 40, 40, 6, 6, 6, 6, 6, 6, 6, 6}, 2500, 16},
                                       {{100, 12, 12, 10, 8, 8, 6, 6, 6, 6, 8, 8, 10, 12, 12, 14}, 2500, 16},
                                       {std::vector<I64>(16, 30), 2500, 16},
                                       {std::vector<I64>(16, 4), 2500, 16},
                                       {{60, 2, 60, 2, 60, 2, 60, 2, 60, 2, 60, 2, 60, 2, 60, 2}, 1000, 4}}) {
        const auto [cap, out] = needle_cap(x.r, x.pm, x.fl);
        L.push_back("needle " + ints_join(x.r) + " permille " + d(x.pm) + " floor " + d(x.fl) + " cap " + d(cap) + " r " + ints_join(out));
    }
    struct Lt {
        std::uint64_t s, p, c, side;
    };
    for (const Lt& x : std::vector<Lt>{{1, 0, 0, 0}, {1, 0, 0, 1}, {7, 3, 2, 1}, {34, 4096, 0, 0}, {34, 4097, 0, 1}, {250, 12, 5, 0}}) {
        const std::uint64_t v = lot_draw(0, x.s, x.p, x.c, x.side);
        const auto e = vary_sizes(v, 8, 12, 3), h = vary_sizes(v, 6, 12, 2);
        L.push_back("lot_draw seed 0 s " + u64s(x.s) + " p " + u64s(x.p) + " c " + u64s(x.c) + " side " + u64s(x.side) + " x " + u64s(v) + " elf " + d(e.first) + "," +
                    d(e.second) + " human " + d(h.first) + "," + d(h.second));
    }
    struct Tt {
        std::uint64_t s, j, i;
    };
    for (const Tt& x : std::vector<Tt>{{1, 1, 0}, {1, 1, 15}, {1, 3, 31}, {91, 2, 7}, {300, 4, 20}}) {
        const std::uint64_t v = trunk_draw(0, x.s, x.j, x.i);
        L.push_back("trunk_draw seed 0 s " + u64s(x.s) + " j " + u64s(x.j) + " i " + u64s(x.i) + " x " + u64s(v) + " mod " + u64s(v % 1000) + " kept700 " +
                    d(v % 1000 < 700 ? 1 : 0));
    }
    return L;
}
// r4: the shipped value of a tuning field from the golden's `field <name> <lo> <hi> <value>` lines.
inline I64 golden_field(const std::string& name) {
    for (const std::string& l : golden_c("field " + name + " ")) {
        const std::size_t at = l.rfind(' ');
        return static_cast<I64>(std::stoll(l.substr(at + 1)));
    }
    return I64{-1};
}
// r4 vector lines: n_g with the shipped tuning (10.14), rule (s2) (10.15) and the square centre C_q.
inline std::vector<std::string> vector_lines_r4() {
    std::vector<std::string> L;
    const I64 pop = golden_field("guild_hall_pop");
    for (const std::string& kn : kinds()) {
        const I64 a = golden_field("guild_halls_" + kn), mx = golden_field("guild_halls_max_" + kn);
        for (const I64 P : {0, 2999, 3000, 5999, 6000, 9000, 100000})
            L.push_back("guild_halls " + kn + " P " + d(P) + " n_g " + d(n_guild_halls(1, a, mx, P, pop)) + " kit0 " + d(n_guild_halls(0, a, mx, P, pop)));
    }
    struct S2 {
        Pt M, Cq;
        I64 shm;
    };
    for (const S2& x : std::vector<S2>{{{24, 32}, {0, 0}, 40}, {{24, 33}, {0, 0}, 40}, {{0, 0}, {0, 0}, 40}, {{-40, 0}, {0, 0}, 40},
                                       {{-41, 0}, {0, 0}, 40}, {{10, 10}, {3, -5}, 1}, {{50, 0}, {10, 0}, 40}}) {
        const I64 d2 = norm2(sub(x.M, x.Cq));
        L.push_back("shop_s2 M " + pt_text(x.M) + " Cq " + pt_text(x.Cq) + " shop_m " + d(x.shm) + " d2 " + d(d2) + " s2 " + d(d2 <= x.shm * x.shm ? 1 : 0));
    }
    for (const auto& [c0, c2] : std::vector<std::pair<Pt, Pt>>{{{10, 10}, {20, 20}}, {{-7, 3}, {6, -8}}, {{-1, -1}, {0, 0}}, {{5, 5}, {-6, -6}}})
        L.push_back("square_centre c0 " + pt_text(c0) + " c2 " + pt_text(c2) + " Cq " + pt_text({rnd(c0.first + c2.first, 2), rnd(c0.second + c2.second, 2)}));
    return L;
}
inline std::vector<std::string> example24c_lines() {
    const I64 a = court_a_s(5770, 50, 340, 300, 700);
    const I64 Rc = isqrt(5770 * 340 / 3142);
    const auto v = vary_sizes(1000003, 8, 12, 3);
    const Pt G = {30, -40};
    const auto [a1, a2] = l_street_dirs(G, {0, 0}, 0);
    std::vector<I64> dots;
    for (const I64 k : {0, 4, 8, 12}) dots.push_back(dot_dir(sub({0, 0}, G), k));
    return {"example24c court Rc " + d(Rc) + " a_s " + d(a) + " b " + d((52 * a / 1000) / 2 * 2 - 4) + " b055 " + d((52 * 300 / 1000) / 2 * 2 - 4),
            "example24c vary lw " + d(v.first) + " ld " + d(v.second),
            "example24c lstreet dots " + ints_join(dots) + " a1 " + d(a1) + " a2 " + d(a2) + " L1 " + d(rnd(40960, 1024)) + " pts " + pts_join(l_street(G, {0, 0}, 0))};
}

// --- the build ring of a stored plan (reading C-8) ----------------------------------------------------------------------
// 10.2 replaces `above` by a_s in the surface S_k and the build ring, so the ring cannot be recovered from the kit alone:
// it is read from the stored surface polygon (part 2, the points S_k = C + off(s_k, k)), less the wall inset when the plan
// is walled and has wall parts. A gate-only plan (10.2 (b)) stores its build ring as the surface and no wall part: the
// founder kit has gate_only_mm > 0 and above < 1000, the row says walled, no part is a wall, and every s_k is at most
// gate_only_m. Returns false for a plan without a surface part (`above` 1000: the 0.55.0 rule holds).
struct KitView {
    std::map<I64, const std::vector<Cell>*> by_race;
    explicit KitView(const World& w) {
        for (const auto& k : w.kit_rows) by_race[k[0].integer] = &k;
    }
    [[nodiscard]] I64 get(I64 race, const std::string& col, I64 absent = 0) const {
        const auto it = by_race.find(race);
        const std::size_t c = kit_col_c(col);
        if (it == by_race.end() || it->second->size() <= c) return absent;
        return (*it->second)[c].integer;
    }
};
inline bool gate_only_plan(const KitView& kv, const std::vector<Cell>& row, const std::vector<const Part*>& parts, Pt C) {
    if (row.size() > 22U) return row[22].integer == 2;   // r4: the stored form (10.2 (d)); 2 is a mountain (gate-only) hold
    const I64 F = row[3].integer;
    if (kv.get(F, "gate_only_mm") <= 0 || kv.get(F, "above", 1000) >= 1000 || row[13].integer != 1) return false;
    const Part* surf = nullptr;
    for (const Part* p : parts) {
        if (p->kind == 3) return false;
        if (p->kind == 2 && surf == nullptr) surf = p;
    }
    if (surf == nullptr || surf->pts.size() != 16) return false;
    const I64 lim = kv.get(F, "gate_only_m", 8);
    for (int k = 0; k < 16; ++k) {
        bool ok = false;
        for (I64 x = 0; x <= lim && !ok; ++x) ok = add(C, off(x, k)) == surf->pts[static_cast<std::size_t>(k)];
        if (!ok) return false;
    }
    return true;
}
inline RingFn ring_c(const World& w) {
    auto kv = std::make_shared<KitView>(w);
    return [kv](const std::vector<Cell>& row, const std::vector<const Part*>& parts, Pt C, const std::vector<I64>& r, std::vector<I64>& b) {
        const Part* surf = nullptr;
        bool walls = false;
        for (const Part* p : parts) {
            if (p->kind == 2 && surf == nullptr) surf = p;
            walls = walls || p->kind == 3;
        }
        if (surf == nullptr || surf->pts.size() != 16) return false;
        const bool gate_only = gate_only_plan(*kv, row, parts, C);
        const I64 inset = kv->get(row[4].integer, "wall_inset");
        b.assign(16, 0);
        for (int k = 0; k < 16; ++k) {
            const auto ku = static_cast<std::size_t>(k);
            // Lead ruling L-C18 (fix round): the surface radius is (r_k x a_s div 1000) div 2 x 2 (P6-08 8, P6-08c 10.2),
            // an even number, and off() can give the same point for two radii (seed 3 at 2048, plan 475, ray 6: 35 and
            // 36), so the even radius is sought first; an odd one only when no even radius gives the point.
            I64 s = -1;
            for (I64 step : {I64{2}, I64{1}}) {
                for (I64 x = 0; x <= std::max<I64>(r[ku], 0) + 2 && s < 0; x += step) {
                    if (add(C, off(x, k)) == surf->pts[ku]) s = x;
                }
            }
            if (s < 0) return false;
            b[ku] = (!gate_only && row[13].integer == 1) ? std::max<I64>(0, s - inset) : s;
        }
        (void)walls;
        return true;
    };
}

// The population a plan is drawn for: the settlement's, or a ruin's last census before its ruin (as plan_kind).
inline I64 plan_pop(const World& w, I64 settlement) {
    for (const auto& s : w.settlements) {
        if (s[0] != settlement) continue;
        I64 pop = s[7];
        if (s[8] >= 0) {
            const auto it = w.census_pop.find(s[0]);
            if (it != w.census_pop.end()) {
                for (const auto& [yr, pp] : it->second) {
                    if (yr < s[8]) pop = pp;
                }
            }
        }
        return pop;
    }
    return 0;
}

// --- 22: invariants 16 to 26 on a stored world ----------------------------------------------------------------------------
struct Scan056 {
    std::vector<std::string> hard;
    I64 veiled = 0, gate_only = 0, galleries = 0, towers = 0, arcs = 0, terraces = 0, trunks = 0, great = 0, below_rows = 0;
    I64 dwelling_short = 0, great_short = 0;
    I64 hill = 0, mountain = 0, governing = 0, guild_halls = 0, shop_rows = 0, gov_short = 0, guild_short = 0, shop_short = 0;   // r4
    std::array<I64, 6> sliver{};   // r5: plans per site_plan.sliver 0..5
    I64 links = 0;
};
// r5 10.16.1, from the spec's text: fill per mille of the disc, across the narrowest of the eight opposite pairs, need
// min(across_<kind>, R); passes when fill >= fill_min and across >= need.
inline bool sliver_passes_c(const std::vector<Pt>& V, Pt C, I64 R, I64 across_kind, I64 fill_min) {
    I64 across = -1;
    for (std::size_t k = 0; k < 8; ++k) {
        const I64 a = isqrt(norm2(sub(V[k], V[k + 8])));
        across = across < 0 ? a : std::min(across, a);
    }
    return p608b_f::plan_fill(C, V, R) >= fill_min && across >= std::min(across_kind, R);
}
inline I64 region_at(const World& w, I64 X, I64 Y) {
    const I64 x = floordiv(X, 16), y = floordiv(Y, 16);
    if (w.region.empty() || x < 0 || y < 0 || x >= w.n || y >= w.n) return 0;
    return w.region[static_cast<std::size_t>(y * w.n + x)];
}
// r5: invariants 15 (ii), 28 and 29 for one non-empty plan (v.Wr set)
inline void sliver_invariants_c(const World& w, const Ground& g, const std::vector<Cell>& row, const PlanView& v, I64 kind, Scan056& out) {
    const std::string P = "p" + d(v.id);
    const I64 sv = row[23].integer;
    const std::string kn = kinds()[static_cast<std::size_t>(kind - 1)];
    if (sv < 0 || sv > 5) {
        out.hard.push_back("28: " + P + " sliver " + d(sv));
        return;
    }
    ++out.sliver[static_cast<std::size_t>(sv)];
    const bool passes = sliver_passes_c(v.V, v.C, row[11].integer, meta_int(w, "plans.sliver_across_" + kn, 0), meta_int(w, "plans.sliver_fill_permille", 0));
    if (passes == (sv == 5)) out.hard.push_back("28: " + P + " sliver " + d(sv) + " and the test " + (passes ? "passes" : "fails"));
    const bool anchor_in = inside(v.V, v.C, {0, 0}) || near_boundary(v.V, {0, 0}, true);
    std::vector<const Part*> links;
    for (const Part* p : v.parts) {
        if (p->kind == 5 && p->use == 8) links.push_back(p);
    }
    out.links += static_cast<I64>(links.size());
    if (sv >= 1 && sv <= 4) {   // 15 (ii), with the bound of reading R-15 (off(r, k) may lie up to 1 m beyond r)
        const I64 lim = std::max({meta_int(w, "plans.sliver_move_max_m", 0), meta_int(w, "plans.centre_max_m", 0), I64{48}}) + 1;
        if (!inside(v.V, v.C, v.C)) out.hard.push_back("15: " + P + " C outside its footprint");
        if (norm2(v.C) > lim * lim) out.hard.push_back("15: " + P + " moved " + d(isqrt(norm2(v.C))) + " m");
        if (region_at(w, v.O.first + v.C.first, v.O.second + v.C.second) != region_at(w, v.O.first, v.O.second))
            out.hard.push_back("15: " + P + " C in another region");
        if (!anchor_in && links.empty()) out.hard.push_back("15: " + P + " anchor off its footprint with no link");
    }
    const std::size_t want = (sv >= 1 && sv <= 4 && !anchor_in) ? 1U : 0U;
    if (links.size() != want) out.hard.push_back("29: " + P + " links " + d(static_cast<I64>(links.size())) + ", want " + d(static_cast<I64>(want)));
    for (const Part* l : links) {
        bool gate_ok = false;
        for (const Part* q : v.parts) {
            if (q->kind == 4 && q->pts.size() == 2 && l->pts.size() == 2 && q->ref == l->ref &&
                Pt{rnd(q->pts[0].first + q->pts[1].first, 2), rnd(q->pts[0].second + q->pts[1].second, 2)} == l->pts[0])
                gate_ok = true;
        }
        if (l->pts.size() != 2 || l->pts[1] != Pt{0, 0} || !gate_ok) {
            out.hard.push_back("29: " + P + " link " + d(l->seq) + " malformed");
            continue;
        }
        const Pt G = l->pts[0];
        bool wet = false, crosses = false;
        for (const Pt q : samples(l->pts).s) {
            wet = wet || g.open_water(v.O.first + q.first, v.O.second + q.second);
            crosses = crosses || (4 * norm2(sub(q, G)) > 36 && inside(v.Wr, v.C, q));
        }
        if (wet) out.hard.push_back("29: " + P + " link on open water");
        if (crosses) out.hard.push_back("29: " + P + " link crosses the town");
    }
}
inline bool quad_dry(const Ground& g, Pt O, const std::vector<Pt>& cs) {
    const Box b = box_of(cs, 0);
    for (I64 y = b.y0; y <= b.y1; ++y) {
        for (I64 x = b.x0; x <= b.x1; ++x) {
            if (in_quad3(cs, {x, y}) && g.wet(O.first + x, O.second + y)) return false;
        }
    }
    return true;
}
inline I64 dwellings_of(const std::vector<const Part*>& ps) {
    I64 n = 0;
    for (const Part* p : ps) n += p->kind == 12 ? p->use : (p->kind == 14 ? static_cast<I64>(p->pts.size()) : 0);
    return n;
}
inline Scan056 scan_invariants_056(const World& w, const Tuning& t) {
    Scan056 out;
    const Ground g{w, t};
    const KitView kv(w);
    const RingFn ring = ring_c(w);
    const bool front = meta_int(w, "plans.frontage", 0) == 1;
    const bool floor_on = meta_int(w, "plans.dwelling_floor", 0) == 1;
    for (const auto& row : w.plan_rows) {
        const I64 pid = row[0].integer;
        const std::string P = "p" + d(pid);
        const I64 F = row[3].integer, W = row[4].integer, decay = row[14].integer;
        const auto ps = w.parts_of(pid);
        const bool empty = ps.empty();
        // 16: the veil from the owner kit, standing and not empty
        const I64 vw = (decay == 0 && !empty) ? kv.get(W, "veil_m") : 0;
        const I64 vwel = vw > 0 ? std::max(vw, kv.get(W, "veil_welcome_m")) : 0;
        if (row.size() < 23U) {
            out.hard.push_back("16: " + P + " site_plan row has " + d(static_cast<I64>(row.size())) + " columns");
            continue;
        }
        // 17 (r4): the stored form, 1 or 2 exactly when the founder kit has a gate-only rule and the plan is not empty
        const I64 form = row[22].integer;
        const bool form_kit = kv.get(F, "gate_only_mm") > 0 && kv.get(F, "above", 1000) < 1000;
        if (form_kit && !empty ? (form != 1 && form != 2) : form != 0) out.hard.push_back("17: " + P + " form " + d(form));
        out.hill += form == 1 ? 1 : 0;
        out.mountain += form == 2 ? 1 : 0;
        if (row[20].integer != vw || row[21].integer != vwel)
            out.hard.push_back("16: " + P + " veil " + d(row[20].integer) + " " + d(row[21].integer) + ", want " + d(vw) + " " + d(vwel));
        out.veiled += row[20].integer > 0 ? 1 : 0;
        if (empty || ps[0]->kind != 1) continue;
        PlanView v;
        v.id = pid;
        v.parts = ps;
        v.O = {16 * row[6].integer + 8, 16 * row[7].integer + 8};
        v.C = {row[9].integer, row[10].integer};
        v.V = ps[0]->pts;
        if (!ring_of(w, row, v, ring)) {
            out.hard.push_back(P + " footprint or kit");
            continue;
        }
        const I64 kind = plan_kind(w, row[2].integer);
        if (row.size() > 23U) sliver_invariants_c(w, g, row, v, kind, out);   // r5
        const std::string kn = kinds()[static_cast<std::size_t>(kind - 1)];
        bool walls = false;
        for (const Part* p : ps) walls = walls || p->kind == 3;
        // 17: a mountain (gate-only) plan has no wall and no tower, and its build ring is within gate_only_m
        if (form == 2) {
            ++out.gate_only;
            for (const Part* p : ps) {
                if (p->kind == 3 || p->kind == 15) {
                    out.hard.push_back("17: " + P + " mountain plan with a wall or tower");
                    break;
                }
            }
            const I64 lim = kv.get(F, "gate_only_m", 8);
            for (int k = 0; k < 16; ++k) {
                bool ok = false;
                for (I64 x = 0; x <= lim && !ok; ++x) ok = add(v.C, off(x, k)) == v.Wr[static_cast<std::size_t>(k)];
                if (!ok) {
                    out.hard.push_back("17: " + P + " gate-only build ring beyond gate_only_m");
                    break;
                }
            }
        }
        // 18: dry at every metre: towers, lot rows, and plots when frontage is 1
        for (const Part* p : ps) {
            if (p->kind == 15 || p->kind == 12 || (front && p->kind == 7 && p->use != 16)) {
                if (!quad_dry(g, v.O, p->pts)) out.hard.push_back("18: " + P + " part " + d(p->seq) + " (kind " + d(p->kind) + ") has a wet metre");
            }
        }
        // 19: galleries
        std::vector<const Part*> below_plots;
        for (const Part* p : ps) {
            if (p->kind == 7 && p->use != 16 && !all_built(v, p->pts)) below_plots.push_back(p);
        }
        for (const Part* p : ps) {
            if (p->kind != 11 || p->use != 3) continue;
            ++out.galleries;
            if (p->pts.size() != 2) {
                out.hard.push_back("19: " + P + " gallery " + d(p->seq) + " is not two points");
                continue;
            }
            const Pt A = p->pts[0], E = p->pts[1];
            bool on_ray = false;
            for (int k = 0; k < 16 && !on_ray; ++k) {
                const auto ku = static_cast<std::size_t>(k);
                // integration: the view cannot always rebuild W_k (the court of 10.2 (a)); A must be a point
                // C + off(b, k) of ray k with b even and at most r_k, as W_k is (the reference checks W_k itself)
                bool a_on_k = v.Wr[ku] == A;
                for (I64 b = 0; !a_on_k && b <= v.r[ku]; b += 2) a_on_k = add(v.C, off(b, k)) == A;
                if (!a_on_k) continue;
                const Pt end = add(v.C, off(((v.r[ku] - 2) / 2) * 2, k));
                const auto S = samples({A, end}).s;
                on_ray = std::find(S.begin(), S.end(), E) != S.end();
            }
            if (!on_ray) out.hard.push_back("19: " + P + " gallery " + d(p->seq) + " does not run out along a ray from W_k");
            for (const Pt q : v.S(p)) {
                bool bad = (!inside(v.V, v.C, q) && !near_boundary(v.V, q, true)) || g.open_water(v.O.first + q.first, v.O.second + q.second);
                for (const Part* b : below_plots) bad = bad || strictly_in(b->pts, q);
                if (bad) {
                    out.hard.push_back("19: " + P + " gallery " + d(p->seq) + " sample " + pt_text(q) + " out, wet or in a hall");
                    break;
                }
            }
        }
        // 20: towers
        std::vector<const Part*> tws;
        for (const Part* p : ps) {
            if (p->kind == 15) tws.push_back(p);
        }
        out.towers += static_cast<I64>(tws.size());
        if (!tws.empty() && !walls) out.hard.push_back("20: " + P + " towers with no wall");
        std::map<Pt, int> tcount;
        for (const Part* p : tws) {
            // L-C1: corners may leave the footprint; every metre point of the tower is inside the map (dry is 18)
            const Box mb = box_of(p->pts, 0);
            bool in_map = true;
            for (I64 y = mb.y0; y <= mb.y1 && in_map; ++y) {
                for (I64 x = mb.x0; x <= mb.x1 && in_map; ++x) {
                    if (!in_quad3(p->pts, {x, y})) continue;
                    const I64 X = v.O.first + x, Y = v.O.second + y;
                    in_map = X >= 0 && Y >= 0 && X <= 16 * w.n - 1 && Y <= 16 * w.n - 1;
                }
            }
            if (!in_map) out.hard.push_back("20: " + P + " tower " + d(p->seq) + " leaves the map");
            if (!clear_of_streets(v, p->pts)) out.hard.push_back("20: " + P + " tower " + d(p->seq) + " crossed by a street");
            const Box b = box_of(p->pts, 0);
            const I64 ys = v.C.second - 2 * floordiv(v.C.second - b.y0, 2), xs = v.C.first - 2 * floordiv(v.C.first - b.x0, 2);
            for (I64 y = ys; y <= b.y1; y += 2) {
                for (I64 x = xs; x <= b.x1; x += 2) {
                    if (strictly_in(p->pts, {x, y})) ++tcount[{x, y}];
                }
            }
        }
        for (const auto& [q, c] : tcount) {
            if (c >= 2) {
                out.hard.push_back("20: " + P + " towers overlap at " + pt_text(q));
                break;
            }
        }
        // 21: the dwelling floor
        const bool dwelling_kit = kv.get(F, "lot_w") > 0 || kv.get(F, "trunk_gap_m") > 0;
        if (floor_on && kind >= 2 && kind <= 5 && dwelling_kit && dwellings_of(ps) == 0) ++out.dwelling_short;
        // 22 (r4): the governing building is a seat or an old seat; a great building only where none stands
        std::vector<I64> uses;
        for (const Part* p : ps) {
            if (p->kind == 7) uses.push_back(p->use);
        }
        const auto n_use = [&](I64 u) { return static_cast<I64>(std::count(uses.begin(), uses.end(), u)); };
        const bool govb = n_use(11) > 0 || n_use(27) > 0;
        const I64 g_code = kv.get(F, "great");
        const bool great_k = meta_int(w, "plans.great_" + kn, 0) == 1 && g_code > 0;
        const bool gov_k = meta_int(w, "plans.gov_" + kn, 0) == 1 && meta_int(w, "plans.great_" + kn, 0) == 0 && g_code > 0;
        out.great += n_use(30);
        out.governing += n_use(31);
        if (great_k && !govb && n_use(30) == 0) ++out.great_short;
        if (n_use(30) > 1 || (n_use(30) == 1 && (!great_k || govb))) out.hard.push_back("22: " + P + " great building on a plan that may not have one");
        // 24 (r4): the governing house
        if (gov_k && !govb && n_use(31) == 0) ++out.gov_short;
        if (n_use(31) > 1 || (n_use(31) == 1 && (!gov_k || govb))) out.hard.push_back("24: " + P + " governing house on a plan that may not have one");
        if (n_use(30) > 0 && n_use(31) > 0) out.hard.push_back("24: " + P + " both a great building and a governing house");
        for (const Part* p : ps) {
            if (p->kind == 7 && p->use == 30 && p->ref != g_code) out.hard.push_back("22: " + P + " great building with ref " + d(p->ref));
            if (p->kind == 7 && p->use == 31 && p->ref != g_code) out.hard.push_back("24: " + P + " governing house with ref " + d(p->ref));
        }
        // 25 (r4): guild halls, refs 1 .. n_g, each once
        const I64 n_g = n_guild_halls(kv.get(F, "guild_halls"), meta_int(w, "plans.guild_halls_" + kn, 0), meta_int(w, "plans.guild_halls_max_" + kn, 0),
                                      plan_pop(w, row[2].integer), std::max<I64>(1, meta_int(w, "plans.guild_hall_pop", 3000)));
        std::set<I64> gh;
        I64 n_gh = 0;
        for (const Part* p : ps) {
            if (p->kind != 7 || p->use != 32) continue;
            ++n_gh;
            if (p->ref < 1 || p->ref > n_g || !gh.insert(p->ref).second) out.hard.push_back("25: " + P + " guild hall ref " + d(p->ref) + ", n_g " + d(n_g));
        }
        out.guild_halls += n_gh;
        out.guild_short += n_g - n_gh;
        // 26 (r4): shop rows, exactly the set 10.15 gives
        std::vector<const Part*> lrows;
        for (const Part* p : ps) {
            if (p->kind == 12) lrows.push_back(p);
        }
        const I64 f_sh = meta_int(w, "plans.shops_" + kn, 0), shm = meta_int(w, "plans.shop_m", 0);
        const bool applies = kv.get(F, "shops") == 1 && shm > 0 && f_sh >= 1;
        std::set<I64> got;
        for (const Part* p : lrows) {
            if (p->width == 1) got.insert(p->seq);
            out.shop_rows += p->width == 1 ? 1 : 0;
        }
        if (!applies) {
            if (!got.empty()) out.hard.push_back("26: " + P + " shop row where 10.15 does not apply");
        } else {
            const Part* sq = nullptr;
            for (const Part* p : ps) {
                if (p->kind == 7 && p->use == 10 && sq == nullptr) sq = p;
            }
            const Pt Cq = sq != nullptr ? Pt{rnd(sq->pts[0].first + sq->pts[2].first, 2), rnd(sq->pts[0].second + sq->pts[2].second, 2)} : v.C;
            const I64 fm = meta_int(w, "plans.front_m", 3);
            std::set<I64> want;
            std::vector<std::pair<std::array<I64, 3>, I64>> rest;
            for (std::size_t pos = 0; pos < lrows.size(); ++pos) {
                const Part* p = lrows[pos];
                if (p->ref < 1 || p->ref > static_cast<I64>(ps.size()) || p->pts.size() < 2U) continue;
                const Part* rp = ps[static_cast<std::size_t>(p->ref - 1)];
                const Pt M = {rnd(p->pts[0].first + p->pts[1].first, 2), rnd(p->pts[0].second + p->pts[1].second, 2)};
                const I64 d2 = norm2(sub(M, Cq));
                const bool mg = (rp->kind == 5 && rp->use == 1) || (rp->kind == 11 && rp->use == 3);
                if ((rp->kind == 5 && sq != nullptr && fronts_square(p->pts, sq->pts, fm)) || (mg && d2 <= shm * shm)) {
                    want.insert(p->seq);
                } else {
                    rest.push_back({{mg ? 0 : 1, d2, static_cast<I64>(pos)}, p->seq});
                }
            }
            std::sort(rest.begin(), rest.end());
            const I64 more = std::max<I64>(0, f_sh - static_cast<I64>(want.size()));
            for (std::size_t i = 0; i < rest.size() && static_cast<I64>(i) < more; ++i) want.insert(rest[i].second);
            if (got != want) out.hard.push_back("26: " + P + " shop rows differ from 10.15's set");
            if (static_cast<I64>(want.size()) < f_sh) ++out.shop_short;
        }
        // 23: arcs
        for (const Part* p : ps) {
            if (p->kind == 13) ++out.terraces;
            if (p->kind == 14) out.trunks += static_cast<I64>(p->pts.size());
            if (p->kind == 12 && p->ref >= 1 && p->ref <= static_cast<I64>(ps.size()) && ps[static_cast<std::size_t>(p->ref - 1)]->kind == 11) ++out.below_rows;
            if (p->kind != 5 || p->use != 7) continue;
            ++out.arcs;
            const std::set<Pt> distinct(p->pts.begin(), p->pts.end());
            if (distinct.size() < 2U) out.hard.push_back("23: " + P + " arc " + d(p->seq) + " has fewer than 2 points");
            for (const Pt q : v.S(p)) {
                if (!inside(v.Wr, v.C, q) || g.wet(v.O.first + q.first, v.O.second + q.second)) {
                    out.hard.push_back("23: " + P + " arc " + d(p->seq) + " leaves the built ground or is wet");
                    break;
                }
            }
        }
    }
    const I64 dm = meta_int(w, "plans.dwelling_missed", 0), gm = meta_int(w, "plans.great_missed", 0), go = meta_int(w, "plans.gate_only", 0);
    if (out.dwelling_short != dm) out.hard.push_back("21: " + d(out.dwelling_short) + " plans without a dwelling, dwelling_missed " + d(dm));
    if (out.great_short != gm) out.hard.push_back("22: " + d(out.great_short) + " plans without a great building, great_missed " + d(gm));
    // 17 (r4): the counter is the number of form-2 plans
    if (out.mountain != go) out.hard.push_back("17: form-2 plans " + d(out.mountain) + ", gate_only " + d(go));
    const I64 gv = meta_int(w, "plans.gov_missed", 0), gu = meta_int(w, "plans.guild_hall_unplaced", 0), sm = meta_int(w, "plans.shop_missed", 0);
    if (out.gov_short != gv) out.hard.push_back("24: " + d(out.gov_short) + " plans without a governing house, gov_missed " + d(gv));
    if (out.guild_short != gu) out.hard.push_back("25: guild halls short " + d(out.guild_short) + ", guild_hall_unplaced " + d(gu));
    if (out.shop_short != sm) out.hard.push_back("26: plans short of shop rows " + d(out.shop_short) + ", shop_missed " + d(sm));
    return out;
}

// The scan rules of 0.56.0 for P6-08's scan (4, 5) and P6-08b's (10 to 14).
inline ScanRules rules_c(const World& w) {
    ScanRules r = rules_of(w);
    r.ring = ring_c(w);
    r.arc_as_lane = true;
    r.below_square = true;
    return r;
}
inline Rules055 rules055_c(const World& w) {
    Rules055 r;
    r.c056 = true;
    r.ring = ring_c(w);
    return r;
}
inline Tuning tuning_of_meta_c(const World& w) {
    Tuning t = tuning_of_meta(w);
    for (const std::string& n : new_tuning_fields_c()) t[n] = meta_int(w, "plans." + n, 0);
    return t;
}

}  // namespace p608c_f
