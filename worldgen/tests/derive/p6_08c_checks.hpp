#pragma once

// P6-08c kit character and the faerie veil, part [C] (docs/specs/p6-08b-richer-race-kits.md r3): the test writer's C++
// port of the reference's [C] primitives (worldgen/tests/reference/p6_08_plans_reference.py `--056`), written from the
// spec, never from the engine's code. It extends p6_08b_checks.hpp (namespace p608b_f) and uses only library API that
// exists before P6-08c (the world reader, stream_key, history::draw).
//
// What is ported: the kit's 43 columns and the four new counters (12, 13), the court of 10.2 (a), the seat bands of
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

inline constexpr const char* VERSION_C = "0.56.0";
inline constexpr I64 SCHEMA_C = 32;
inline constexpr const char* REPORT_HEADER_C = "# worldgen report v15";
inline constexpr I64 STREAM_COUNT_C = 172;   // 171 derive.plans.trunk, 172 derive.plans.lot (18)

// --- 12, 13: the kit's 43 columns, the 13 counters ------------------------------------------------------------------------
inline const std::vector<std::string>& new_kit_fields_c() {
    static const std::vector<std::string> n = {"terrace_mm", "gate_only_mm", "gate_only_m", "court_m2k", "court_max", "galleries", "arc",
                                               "arc_2",      "tunnel_loops", "trunk_gap_m", "trunk_m",   "tower_every", "tower_m", "grid_main",
                                               "veil_m",     "veil_welcome_m", "lot_vary",  "great",     "great_m"};
    return n;
}
inline const std::vector<std::string>& new_tuning_fields_c() {
    static const std::vector<std::string> n = {"terrace_max", "trunk_keep",   "shrine_m",    "sanctum_m",   "harbour_m",          "mine_m",
                                               "chapter_m",   "chapter_max",  "great_hamlet", "great_village", "great_town",       "great_city",
                                               "great_fortress", "seat_near_permille", "needle_permille", "needle_floor_m", "dwelling_floor"};
    return n;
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
    static const std::vector<std::string> c = {"gate_only", "needle_capped", "great_missed", "dwelling_missed"};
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
inline const std::vector<std::string>& landmark_words_c() {   // uses 24 to 30
    static const std::vector<std::string> w = {"shrine", "sanctum", "harbour house", "old seat", "mine head", "chapter house", "great building"};
    return w;
}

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
            I64 s = -1;
            for (I64 x = 0; x <= std::max<I64>(r[ku], 0) + 2 && s < 0; x += 1) {
                if (add(C, off(x, k)) == surf->pts[ku]) s = x;
            }
            if (s < 0) return false;
            b[ku] = (!gate_only && row[13].integer == 1) ? std::max<I64>(0, s - inset) : s;
        }
        (void)walls;
        return true;
    };
}

// --- 22: invariants 16 to 23 on a stored world ----------------------------------------------------------------------------
struct Scan056 {
    std::vector<std::string> hard;
    I64 veiled = 0, gate_only = 0, galleries = 0, towers = 0, arcs = 0, terraces = 0, trunks = 0, great = 0, below_rows = 0;
    I64 dwelling_short = 0, great_short = 0;
};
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
        if (row.size() < 22U) {
            out.hard.push_back("16: " + P + " site_plan row has " + d(static_cast<I64>(row.size())) + " columns");
            continue;
        }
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
        const std::string kn = kinds()[static_cast<std::size_t>(kind - 1)];
        bool walls = false;
        for (const Part* p : ps) walls = walls || p->kind == 3;
        // 17: gate-only plans have no wall and a build ring within gate_only_m (C-8 recognises them)
        if (gate_only_plan(kv, row, ps, v.C)) ++out.gate_only;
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
                if (v.Wr[ku] != A) continue;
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
            bool in_v = true;
            for (const Pt c : p->pts) in_v = in_v && inside(v.V, v.C, c);
            if (!in_v) out.hard.push_back("20: " + P + " tower " + d(p->seq) + " outside the footprint");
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
        // 22: the great building
        bool hist = false, great = false;
        for (const Part* p : ps) {
            if (p->kind != 7) continue;
            hist = hist || (p->use >= 11 && p->use <= 15) || (p->use >= 24 && p->use <= 29);
            great = great || p->use == 30;
        }
        for (const Part* p : ps) {
            if (p->kind == 7 && p->use == 30) {
                ++out.great;
                if (hist || p->ref != kv.get(F, "great")) out.hard.push_back("22: " + P + " great building beside a history landmark or with ref " + d(p->ref));
            }
        }
        if (meta_int(w, "plans.great_" + kn, 0) == 1 && kv.get(F, "great") > 0 && !hist && !great) ++out.great_short;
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
    // 17: a walled plan with no wall part and a ring within gate_only_m is gate-only; an unwalled gate-only plan cannot be
    // told apart from a small ring in a stored world, so the counter bounds the walled ones only (reading C-8)
    if (out.gate_only > go) out.hard.push_back("17: " + d(out.gate_only) + " walled gate-only plans recognised, gate_only " + d(go) + " (reading C-8)");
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
