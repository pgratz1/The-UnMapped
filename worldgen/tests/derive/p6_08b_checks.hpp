#pragma once

// P6-08b richer race kits, part [B] (docs/specs/p6-08b-richer-race-kits.md r1): the test writer's C++ port of the new
// primitives of the reference worldgen/tests/reference/p6_08_plans_reference.py (`use_055()`), written from the spec,
// never from the engine's code. It extends p6_08_checks.hpp (namespace p608_f) and uses only library API that exists
// before P6-08b.
//
// What is ported: the within test of 2 (three cases), strictly inside, edge midpoints, fill (2), fronting on a line and on
// the square (3), the closed quadrilateral test by the first three corners, chords, lot geometry and `lot_quads` (7), the
// kit's 24 columns and the 12-byte civic blob (12, 15.1), the 100 tuning fields' new names and the 109 meta keys (13), the
// vector and worked-example lines of the golden file (so that the port is checked against the reference before
// integration), and the independent scans of invariants 10 to 15 (22) over a stored world. The plan grammar of 4 to 7 is
// not ported: the engine meets it through the golden file's per-plan hashes and the hand grids.
//
// Cost: every scan prefilters by the bounding box of the quadrilateral (grown by the test radius) before any exact test;
// no square root is taken per pair (the P6-08 slow suite's lesson).

#include <algorithm>
#include <array>
#include <functional>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "p6_08_checks.hpp"

namespace p608b_f {

using namespace p608_f;

inline constexpr const char* VERSION_B = "0.55.0";
inline constexpr I64 SCHEMA_B = 31;
inline constexpr const char* REPORT_HEADER_B = "# worldgen report v14";
inline constexpr I64 STREAM_COUNT_B = 170;   // P6-08b adds no stream (18)

// --- 2: within D of a segment (2D = n), three cases --------------------------------------------------------------------
inline bool within(Pt P, Pt A, Pt B, I64 n) {
    const I64 L2 = norm2(sub(B, A));
    const I64 tt = (P.first - A.first) * (B.first - A.first) + (P.second - A.second) * (B.second - A.second);
    if (tt <= 0) return 4 * norm2(sub(P, A)) <= n * n;
    if (tt >= L2) return 4 * norm2(sub(P, B)) <= n * n;
    const I64 c = cross(sub(B, A), sub(P, A));
    return 4 * c * c <= n * n * L2;
}
inline bool within_poly(const std::vector<Pt>& Q, Pt P, I64 n, bool closed = true) {
    const std::size_t k = Q.size();
    if (k == 1) return within(P, Q[0], Q[0], n);
    for (std::size_t i = 0; i < (closed ? k : k - 1); ++i) {
        if (within(P, Q[i], Q[(i + 1) % k], n)) return true;
    }
    return false;
}
// fill(C) = area2 x 10^6 div (6284 R^2); 1000 when R = 0
inline I64 plan_fill(Pt C, const std::vector<Pt>& V, I64 R) {
    if (R == 0) return 1000;
    I64 a2 = 0;
    for (std::size_t k = 0; k < 16; ++k) a2 += cross(sub(V[k], C), sub(V[(k + 1) % 16], C));
    return floordiv(a2 * 1000000, 6284 * R * R);
}
inline std::vector<Pt> midpoints(const std::vector<Pt>& cs) {
    std::vector<Pt> out;
    for (std::size_t j = 0; j < 4; ++j) out.push_back({rnd(cs[j].first + cs[(j + 1) % 4].first, 2), rnd(cs[j].second + cs[(j + 1) % 4].second, 2)});
    return out;
}
// strictly inside: the closed test and not within 1.5 of the boundary
inline bool strictly_in(const std::vector<Pt>& cs, Pt P) { return in_plot(cs, P) && !within_poly(cs, P, 3); }

struct Box {
    I64 x0, x1, y0, y1;
    [[nodiscard]] bool has(Pt P) const { return P.first >= x0 && P.first <= x1 && P.second >= y0 && P.second <= y1; }
};
inline Box box_of(const std::vector<Pt>& cs, I64 grow) {
    Box b{cs[0].first, cs[0].first, cs[0].second, cs[0].second};
    for (const Pt c : cs) {
        b.x0 = std::min(b.x0, c.first);
        b.x1 = std::max(b.x1, c.first);
        b.y0 = std::min(b.y0, c.second);
        b.y1 = std::max(b.y1, c.second);
    }
    b.x0 -= grow;
    b.x1 += grow;
    b.y0 -= grow;
    b.y1 += grow;
    return b;
}

// --- 3: fronting ---------------------------------------------------------------------------------------------------------
// some sample of the street within (w + 2 front_m)/2 of the quadrilateral's boundary
inline bool fronts_line(const std::vector<Pt>& cs, const std::vector<Pt>& S, I64 w, I64 fm) {
    const I64 n = w + 2 * fm;
    const Box b = box_of(cs, n / 2 + 1);
    for (const Pt q : S) {
        if (b.has(q) && within_poly(cs, q, n)) return true;
    }
    return false;
}
// two quadrilaterals within front_m of each other: a corner of one within front_m of a side of the other, both ways
inline bool fronts_square(const std::vector<Pt>& cs, const std::vector<Pt>& sq, I64 fm) {
    const I64 n = 2 * fm;
    for (const auto& [a, b] : std::array<std::pair<const std::vector<Pt>*, const std::vector<Pt>*>, 2>{{{&cs, &sq}, {&sq, &cs}}}) {
        for (const Pt c : *a) {
            for (std::size_t i = 0; i < 4; ++i) {
                if (within(c, (*b)[i], (*b)[(i + 1) % 4], n)) return true;
            }
        }
    }
    return false;
}
// the closed test with the orientation taken from the first three corners (7)
inline bool in_quad3(const std::vector<Pt>& cs, Pt P) {
    const I64 a2 = cross(sub(cs[1], cs[0]), sub(cs[2], cs[0]));
    const I64 sg = a2 > 0 ? 1 : -1;
    for (std::size_t i = 0; i < 4; ++i) {
        const Pt a = cs[i], b = cs[(i + 1) % 4];
        if (cross(sub(b, a), sub(P, a)) * sg < 0) return false;
    }
    return true;
}

// --- 7: lots --------------------------------------------------------------------------------------------------------------
inline std::vector<std::vector<Pt>> lot_quads(const std::vector<Pt>& pts, I64 n) {
    const Pt fs = pts[0], fe = pts[1], be = pts[2], bs = pts[3];
    const auto at = [n](Pt s, Pt e, I64 i) { return Pt{s.first + rnd((e.first - s.first) * i, n), s.second + rnd((e.second - s.second) * i, n)}; };
    std::vector<std::vector<Pt>> out;
    for (I64 i = 0; i < n; ++i) out.push_back({at(fs, fe, i), at(fs, fe, i + 1), at(bs, be, i + 1), at(bs, be, i)});
    return out;
}
inline std::vector<std::pair<Pt, Pt>> chords(const std::vector<Pt>& pts) {
    std::vector<std::pair<Pt, Pt>> segs, out;
    for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
        if (pts[i] != pts[i + 1]) segs.push_back({pts[i], pts[i + 1]});
    }
    for (std::size_t i = 0; i < segs.size();) {
        const int bb = bearing(sub(segs[i].second, segs[i].first));
        std::size_t j = i;
        while (j + 1 < segs.size() && bearing(sub(segs[j + 1].second, segs[j + 1].first)) == bb) ++j;
        out.push_back({segs[i].first, segs[j].second});
        i = j + 1;
    }
    return out;
}
struct LotGeometry {
    std::vector<Pt> F;
    int d = 0;
    Pt o1, o2;
    std::vector<std::vector<Pt>> lots;
};
inline LotGeometry lot_geometry(Pt A, Pt B, I64 lw, I64 ld, I64 w, I64 sg) {
    LotGeometry g;
    const Pt v = sub(B, A);
    g.d = bearing(v);
    const I64 L = isqrt(norm2(v));
    const I64 ns = L / lw;
    if (ns > 0) {
        for (I64 l = 0; l <= ns; ++l) g.F.push_back(add(A, {rnd(v.first * l * lw, L), rnd(v.second * l * lw, L)}));
    }
    const I64 e = (w + 1) / 2 + 1;
    g.o1 = off(e, g.d + sg);
    g.o2 = off(e + ld, g.d + sg);
    for (I64 l = 0; l < ns; ++l) {
        const auto lu = static_cast<std::size_t>(l);
        g.lots.push_back({add(g.F[lu], g.o1), add(g.F[lu + 1], g.o1), add(g.F[lu + 1], g.o2), add(g.F[lu], g.o2)});
    }
    return g;
}

// --- 12, 13, 15.1: kits, tuning, meta --------------------------------------------------------------------------------------
// The new kit columns, in table order after `lanes`: lot_w, lot_d, civic (blob), tunnel. Shipped values (12, Paul's
// answers of 2026-12-18) as the reference's `shipped_kits` under 0.55.0.
inline const std::vector<std::string>& civic_words() {   // uses 17 to 23
    static const std::vector<std::string> w = {"market", "hall", "inn", "well", "smithy", "granary", "wayshrine"};
    return w;
}
template <class B>
inline std::vector<I64> civic_of_blob(const B& b) {
    std::vector<I64> out;
    for (std::size_t i = 0; i + 1 < b.size(); i += 2) out.push_back(static_cast<I64>(static_cast<std::uint8_t>(b[i])) | (static_cast<I64>(static_cast<std::uint8_t>(b[i + 1])) << 8));
    return out;
}
// The kit table's columns (24) by name.
inline const std::vector<std::string>& kit_columns() {
    static const std::vector<std::string> c = {"race", "key",   "size",  "rays",      "jitter",   "max_grade", "above", "weave",
                                               "ring", "grid",  "street", "wall_kind", "walled",  "wall_inset", "core",  "home_use",
                                               "clear", "thin", "square", "lanes",     "lot_w",   "lot_d",      "civic", "tunnel"};
    return c;
}
inline std::size_t kit_col(const std::string& name) {
    const auto& c = kit_columns();
    return static_cast<std::size_t>(std::find(c.begin(), c.end(), name) - c.begin());
}
// The nine counters of 13: P6-08's four and P6-08b's five.
inline const std::vector<std::string>& counters() {
    static const std::vector<std::string> c = {"empty",     "landmarks_unplaced",  "floor_applied",       "rays_cut",     "recentred",
                                               "landmarks_by_access", "landmarks_unreached", "civic_unplaced", "floor_missed"};
    return c;
}
inline I64 meta_int(const World& w, const std::string& key, I64 absent) {
    const auto it = w.meta.find(key);
    return it == w.meta.end() ? absent : std::stoll(it->second);
}

// The P6-08 tuning fields and the P6-08b scan rules as the world's meta states them (16: every field is a meta key).
inline Tuning tuning_of_meta(const World& w) {
    Tuning t = shipped_tuning();
    for (auto& [k, v] : t) v = meta_int(w, "plans." + k, v);
    return t;
}
inline ScanRules rules_of(const World& w) {
    ScanRules r;
    r.seat_slot_exempt = meta_int(w, "plans.frontage", 0) != 1;
    r.access_as_lane = true;
    r.gate_shore = meta_int(w, "plans.gate_shore_m", 16);
    return r;
}

// --- the golden file -------------------------------------------------------------------------------------------------------
inline std::vector<std::string> golden_lines_b() {
    std::vector<std::string> L;
    for (const std::string& l : file_lines(source_path("worldgen/tests/golden/p6-08b-plans.txt"))) {
        if (!l.empty() && l[0] != '#') L.push_back(l);
    }
    return L;
}
inline std::vector<std::string> golden_b(const std::string& prefix) {
    static const std::vector<std::string> all = golden_lines_b();
    std::vector<std::string> out;
    for (const std::string& l : all) {
        if (l.rfind(prefix, 0) == 0) out.push_back(l);
    }
    return out;
}
inline std::vector<std::string> identity_lines_b() {
    std::vector<std::string> L;
    for (const std::string& l : file_lines(source_path("worldgen/tests/golden/p6-08b-identity.txt"))) {
        if (!l.empty() && l[0] != '#') L.push_back(l);
    }
    return L;
}

// --- the vector and example lines (the reference's vector_lines_055 and example24_lines, the kit lines excepted) -----------
inline std::string pt_text(Pt p) { return d(p.first) + "," + d(p.second); }
inline std::string pts_join(const std::vector<Pt>& p) {
    std::string s;
    for (std::size_t i = 0; i < p.size(); ++i) s += (i ? ";" : "") + pt_text(p[i]);
    return s;
}
inline std::string quads_join(const std::vector<std::vector<Pt>>& q) {
    std::string s;
    for (std::size_t i = 0; i < q.size(); ++i) s += (i ? " " : "") + pts_join(q[i]);
    return s.empty() ? "-" : s;
}
inline std::vector<std::string> vector_lines_b() {
    std::vector<std::string> L;
    struct W {
        Pt P, A, B;
        I64 n;
    };
    for (const W& x : std::vector<W>{{{-3, 4}, {0, 0}, {10, 0}, 10}, {{-3, 4}, {0, 0}, {10, 0}, 9}, {{13, 4}, {0, 0}, {10, 0}, 10},
                                     {{13, 4}, {0, 0}, {10, 0}, 9},  {{5, 3}, {0, 0}, {10, 0}, 6},   {{5, 3}, {0, 0}, {10, 0}, 5},
                                     {{0, 0}, {0, 0}, {10, 0}, 0},   {{40, 0}, {32, -4}, {48, -4}, 12}, {{40, 0}, {32, -4}, {48, -4}, 7},
                                     {{7, 7}, {0, 0}, {0, 0}, 20},   {{7, 7}, {0, 0}, {0, 0}, 19},   {{3, 9}, {0, 0}, {8, 8}, 6}})
        L.push_back("within " + pt_text(x.P) + " " + pt_text(x.A) + " " + pt_text(x.B) + " " + d(x.n) + " " + d(within(x.P, x.A, x.B, x.n) ? 1 : 0));
    const std::vector<Pt> st = samples({{60, 0}, {20, 0}}).s;
    for (const I64 y : {4, 6, 7}) {
        const auto cs = plot_corners({40, -(y + 8)}, 8, 12);
        L.push_back("fronts_line edge " + d(y) + " " + pts_join(cs) + " " + d(fronts_line(cs, st, 6, 3) ? 1 : 0));
    }
    const auto sq = plot_corners({0, 0}, 4, 0);
    for (const I64 gap : {2, 3, 4}) L.push_back("fronts_square gap " + d(gap) + " " + d(fronts_square(plot_corners({4 + gap + 4, 0}, 4, 0), sq, 3) ? 1 : 0));
    L.push_back("fronts_square offset " + d(fronts_square(plot_corners({11, 9}, 4, 0), sq, 3) ? 1 : 0));
    for (const I64 R : {16, 46, 80, 140}) {
        std::vector<Pt> full, half;
        for (I64 k = 0; k < 16; ++k) {
            full.push_back(off(R, k));
            half.push_back(off(k <= 8 ? R : 0, k));
        }
        L.push_back("fill R " + d(R) + " full " + d(plan_fill({0, 0}, full, R)) + " half " + d(plan_fill({0, 0}, half, R)) + " zeroR " +
                    d(plan_fill({0, 0}, full, 0)));
    }
    for (const auto& cs : std::vector<std::vector<Pt>>{{{32, -20}, {32, -4}, {48, -4}, {48, -20}}, {{0, 0}, {3, 0}, {3, 5}, {0, 5}}, {{-7, -3}, {7, -3}, {7, 3}, {-7, 3}}})
        L.push_back("midpoints " + pts_join(cs) + " " + pts_join(midpoints(cs)));
    const std::vector<Pt> q4 = {{32, -20}, {32, -4}, {48, -4}, {48, -20}};
    for (const Pt P : std::vector<Pt>{{40, -12}, {40, -4}, {40, -5}, {40, -6}, {31, -12}, {33, -12}, {34, -12}})
        L.push_back("strictly_inside " + pt_text(P) + " " + d(strictly_in(q4, P) ? 1 : 0));
    for (const auto& pts : std::vector<std::vector<Pt>>{{{0, 0}, {8, 0}, {16, 0}, {16, 8}}, {{0, 0}, {0, 0}, {5, 0}, {9, 0}, {9, 0}, {9, 3}},
                                                         {{0, 0}, {10, 4}, {20, 8}, {20, 8}, {30, 12}}, {{4, 4}}}) {
        std::string c;
        for (const auto& [a, b] : chords(pts)) c += (c.empty() ? "" : " ") + pt_text(a) + ">" + pt_text(b);
        L.push_back("chords " + pts_join(pts) + " " + (c.empty() ? "-" : c));
    }
    struct G {
        Pt A, B;
        I64 lw, ld, w, sg;
    };
    for (const G& x : std::vector<G>{{{60, 0}, {20, 0}, 8, 14, 6, -4}, {{60, 0}, {20, 0}, 8, 14, 6, 4}, {{0, 0}, {30, 30}, 8, 10, 4, 4}, {{0, 0}, {7, 0}, 8, 10, 4, 4}}) {
        const LotGeometry g = lot_geometry(x.A, x.B, x.lw, x.ld, x.w, x.sg);
        L.push_back("lots " + pt_text(x.A) + " " + pt_text(x.B) + " w " + d(x.lw) + " d " + d(x.ld) + " street " + d(x.w) + " side " + d(x.sg) +
                    " | d " + d(g.d) + " e " + pt_text(g.o1) + " " + pt_text(g.o2) + " F " + (g.F.empty() ? "-" : pts_join(g.F)) + " | " + quads_join(g.lots));
    }
    for (const auto& [pts, n] : std::vector<std::pair<std::vector<Pt>, I64>>{{{{60, 4}, {44, 4}, {44, 18}, {60, 18}}, 2},
                                                                             {{{0, 0}, {-25, 0}, {-25, 12}, {0, 12}}, 3},
                                                                             {{{0, 0}, {17, 7}, {13, 17}, {-4, 10}}, 4},
                                                                             {{{5, 5}, {13, 5}, {13, 15}, {5, 15}}, 1}})
        L.push_back("lot_quads " + pts_join(pts) + " n " + d(n) + " | " + quads_join(lot_quads(pts, n)));
    return L;
}
inline std::vector<std::string> example24_lines() {
    std::vector<std::string> L;
    const Pt A = {60, 0}, B = {20, 0};
    const std::vector<Pt> S = samples({A, B}).s;
    L.push_back("example24 samples n " + d(static_cast<I64>(S.size()) - 1) + " q0 " + pt_text(S[0]) + " q20 " + pt_text(S[20]) + " q39 " + pt_text(S[39]) +
                " last " + pt_text(S.back()));
    const int dd = bearing(sub(S[22], S[18]));
    const I64 a = 16, w = 6, e = (w + 1) / 2 + 1 + a / 2;
    const Pt Sc = add(S[20], off(e, dd + 4));
    const auto cs = plot_corners(Sc, a / 2, dd);
    L.push_back("example24 slot d " + d(dd) + " e " + d(e) + " off " + pt_text(off(e, dd + 4)) + " S " + pt_text(Sc) + " corners " + pts_join(cs));
    L.push_back("example24 offs " + pt_text(off(8, 12)) + " " + pt_text(off(-8, 12)) + " " + pt_text(off(8, 0)) + " " + pt_text(off(-8, 0)));
    const Pt P_ = S[20], A_ = cs[1], B_ = cs[2];
    const I64 L2 = norm2(sub(B_, A_));
    const I64 tt = (P_.first - A_.first) * (B_.first - A_.first) + (P_.second - A_.second) * (B_.second - A_.second);
    const I64 cr = cross(sub(B_, A_), sub(P_, A_));
    const I64 n = w + 2 * 3;
    bool clear = true;
    for (const Pt q : S) clear = clear && !strictly_in(cs, q);
    L.push_back("example24 fronting L2 " + d(L2) + " t " + d(tt) + " cross " + d(cr) + " lhs " + d(4 * cr * cr) + " rhs " + d(n * n * L2) + " fronts " +
                d(fronts_line(cs, S, w, 3) ? 1 : 0) + " clear " + d(clear ? 1 : 0));
    const LotGeometry g = lot_geometry(A, B, 8, 14, w, -4);
    L.push_back("example24 lots L " + d(isqrt(norm2(sub(B, A)))) + " ns " + d(static_cast<I64>(g.lots.size())) + " e " + d((w + 1) / 2 + 1) + " o1 " +
                pt_text(g.o1) + " o2 " + pt_text(g.o2) + " lot0 " + pts_join(g.lots[0]));
    const std::vector<Pt> row1 = {add(g.F[0], g.o1), add(g.F[2], g.o1), add(g.F[2], g.o2), add(g.F[0], g.o2)};
    const std::vector<Pt> row2 = {add(g.F[3], g.o1), add(g.F[5], g.o1), add(g.F[5], g.o2), add(g.F[3], g.o2)};
    L.push_back("example24 row1 " + pts_join(row1) + " row2 " + pts_join(row2) + " fronts " + d(fronts_line(row1, S, w, 3) ? 1 : 0) + " within " +
                d(within({52, 0}, row1[0], row1[1], n) ? 1 : 0));
    const Bytes blob = encode_points(row1);
    std::string hx;
    static const char* H = "0123456789ABCDEF";
    for (std::size_t i = 0; i < blob.size(); ++i) {
        if (i) hx += ' ';
        hx += H[blob[i] >> 4];
        hx += H[blob[i] & 15U];
    }
    L.push_back("example24 blob " + hx + " bytes " + d(static_cast<I64>(blob.size())));
    L.push_back("example24 lot_quads " + quads_join(lot_quads(row1, 2)));
    return L;
}

// --- 3 on stored parts (`PlanIndex::fronts`) and the scans of 22 -----------------------------------------------------------
inline constexpr std::array<I64, 3> M_USES = {11, 12, 13};   // seat, temple, guild house
inline bool m_use(I64 u, bool c056 = false) {   // P6-08c 3: the old seat (27) and the great building (30) join M
    // P6-08c lead ruling L-C16 (fix round reading R-6): the great building (30) and the governing house (31) front by the
    // class of a plot not in M, since the governing building's last resort may place them so
    return std::find(M_USES.begin(), M_USES.end(), u) != M_USES.end() || (c056 && u == 27);
}
// P6-08c: the rules of 0.56.0 for the scans of 10 to 15 (p6_08c_checks.hpp sets them).
using RingFn = std::function<bool(const std::vector<Cell>& row, const std::vector<const Part*>& parts, Pt C, const std::vector<I64>& r,
                                  std::vector<I64>& b)>;
struct Rules055 {
    bool c056 = false;   // kinds 13 to 15, arcs, uses 24 to 30, below lot rows along galleries
    RingFn ring;         // the build ring when `above` alone does not give it (10.2)
};

struct PlanView {   // one stored plan with its ring
    I64 id = 0;
    Pt O, C;
    std::vector<Pt> V, Wr;
    std::vector<I64> r;
    std::vector<const Part*> parts;   // in seq order; parts[i]->seq == i + 1
    std::map<const Part*, std::vector<Pt>> samp;
    const std::vector<Pt>& S(const Part* p) {
        auto it = samp.find(p);
        if (it == samp.end()) it = samp.emplace(p, samples(p->pts).s).first;
        return it->second;
    }
};
inline bool all_built(const PlanView& v, const std::vector<Pt>& cs) {
    for (const Pt c : cs) {
        if (!inside(v.Wr, v.C, c)) return false;
    }
    return true;
}
inline bool clear_of_streets(PlanView& v, const std::vector<Pt>& cs) {
    const Box b = box_of(cs, 0);
    for (const Part* q : v.parts) {
        if (q->kind != 5) continue;
        for (const Pt s : v.S(q)) {
            if (b.has(s) && strictly_in(cs, s)) return false;
        }
    }
    return true;
}
inline bool part_fronts(PlanView& v, std::size_t i, I64 fm, bool c056 = false) {
    const Part* pt = v.parts[i];
    const I64 seq = static_cast<I64>(i + 1);
    if (pt->kind == 12) {
        if (pt->ref < 1 || pt->ref > static_cast<I64>(v.parts.size())) return false;
        const Part* st = v.parts[static_cast<std::size_t>(pt->ref - 1)];
        if (c056 && st->kind == 11 && st->use == 3)   // P6-08c 10.10.2: a below row fronts its gallery
            return fronts_line(pt->pts, v.S(st), st->width, fm) && clear_of_streets(v, pt->pts);
        return st->kind == 5 && fronts_line(pt->pts, v.S(st), st->width, fm) && clear_of_streets(v, pt->pts);
    }
    if (pt->kind != 7) return false;
    const I64 use = pt->use;
    const std::vector<Pt>& cs = pt->pts;
    if (use == 10 || use == 16) return true;
    if (!all_built(v, cs)) {   // a below plot: a tunnel chain to C
        std::size_t cur = v.parts.size();
        for (std::size_t j = 0; j < v.parts.size(); ++j) {
            if (v.parts[j]->kind == 11 && v.parts[j]->use == 1 && v.parts[j]->ref == seq) {
                cur = j;
                break;
            }
        }
        for (std::size_t step = 0; cur < v.parts.size() && step < v.parts.size(); ++step) {
            const Pt end = v.parts[cur]->pts.back();
            if (end == v.C) return true;
            std::size_t nxt = v.parts.size();
            for (std::size_t j = 0; j < cur && nxt == v.parts.size(); ++j) {
                if (v.parts[j]->kind != 11) continue;
                const auto& sj = v.S(v.parts[j]);
                if (std::find(sj.begin(), sj.end(), end) != sj.end()) nxt = j;
            }
            cur = nxt;
        }
        return false;
    }
    if (!clear_of_streets(v, cs)) return false;
    for (const Part* q : v.parts) {
        if (q->kind != 5) continue;
        const bool ok = m_use(use, c056) ? q->use == 1
                                         : (q->use == 1 || q->use == 2 || q->use == 3 || q->use == 5 || q->use == 6 || (c056 && q->use == 7));
        if (ok && fronts_line(cs, v.S(q), q->width, fm)) return true;
    }
    const Part* sq = nullptr;
    for (const Part* q : v.parts) {
        if (q->kind == 7 && q->use == 10) {
            sq = q;
            break;
        }
    }
    if (sq != nullptr && fronts_square(cs, sq->pts, fm)) return true;
    if (m_use(use, c056)) {   // the end of its own access lane on a main street or at the square
        for (const Part* q : v.parts) {
            if (q->kind != 5 || q->use != 6 || q->ref != seq) continue;
            const Pt far = q->pts.back();
            for (const Part* m : v.parts) {
                if (m->kind != 5 || m->use != 1) continue;
                const auto& sm = v.S(m);
                if (std::find(sm.begin(), sm.end(), far) != sm.end()) return true;
            }
            if (sq != nullptr && near_boundary(sq->pts, far, true)) return true;
        }
    }
    return false;
}

struct Scan055 {
    std::vector<std::string> hard;   // invariants 10 to 14 and 15's anchor test where the spec binds
    std::vector<std::string> soft;   // 15's anchor test on plans the stored world cannot show were recentred (B-26)
    I64 floor_short = 0, civic_short = 0, plans_scanned = 0, lot_rows = 0, lots = 0, tunnels = 0, access = 0, below = 0;
};

// The ring of a stored plan as p608_f::scan_invariants recovers it (r_k from the footprint, b_k from `above` and
// `wall_inset`).
inline bool ring_of(const World& w, const std::vector<Cell>& row, PlanView& v, const RingFn& ring = {}) {
    std::map<I64, const std::vector<Cell>*> kit_by_race;
    for (const auto& k : w.kit_rows) kit_by_race[k[0].integer] = &k;
    const auto kf = kit_by_race.find(row[3].integer), kw = kit_by_race.find(row[4].integer);
    if (kf == kit_by_race.end() || kw == kit_by_race.end() || v.V.size() != 16) return false;
    const I64 above = (*kf->second)[6].integer, inset = (*kw->second)[13].integer;
    const bool walled = row[13].integer == 1;
    v.r.assign(16, 0);
    v.Wr.assign(16, v.C);
    for (int k = 0; k < 16; ++k) {
        const auto ku = static_cast<std::size_t>(k);
        for (I64 x = 0; x <= 600; x += 2) {
            if (add(v.C, off(x, k)) == v.V[ku]) {
                v.r[ku] = x;
                break;
            }
        }
        I64 b = above == 1000 ? v.r[ku] : (v.r[ku] * above / 1000) / 2 * 2;
        if (walled) b = std::max<I64>(0, b - inset);
        v.Wr[ku] = add(v.C, off(b, k));
    }
    if (ring) {
        std::vector<I64> b(16, 0);
        if (ring(row, v.parts, v.C, v.r, b)) {
            for (int k = 0; k < 16; ++k) v.Wr[static_cast<std::size_t>(k)] = add(v.C, off(b[static_cast<std::size_t>(k)], k));
        }
    }
    return true;
}
inline I64 plan_kind(const World& w, I64 settlement) {
    I64 kind = 1;
    for (const auto& s : w.settlements) {
        if (s[0] != settlement) continue;
        kind = s[6];
        if (s[8] >= 0) {
            const auto it = w.census_kind.find(s[0]);
            if (it != w.census_kind.end()) {
                for (const auto& [yr, kd] : it->second) {
                    if (yr < s[8]) kind = kd;
                }
            }
        }
    }
    return std::clamp<I64>(kind, 1, 5);
}

inline Scan055 scan_invariants_055(const World& w, const Tuning& t, const Rules055& rules = {}) {
    const bool c056 = rules.c056;
    Scan055 out;
    const Ground g{w, t};
    const I64 fm = meta_int(w, "plans.front_m", 3);
    const bool front = meta_int(w, "plans.frontage", 0) == 1;
    std::map<I64, const std::vector<Cell>*> kit_by_race;
    for (const auto& k : w.kit_rows) kit_by_race[k[0].integer] = &k;
    for (const auto& row : w.plan_rows) {
        const I64 pid = row[0].integer;
        PlanView v;
        v.id = pid;
        v.parts = w.parts_of(pid);
        if (v.parts.empty() || v.parts[0]->kind != 1) continue;
        ++out.plans_scanned;
        v.O = {16 * row[6].integer + 8, 16 * row[7].integer + 8};
        v.C = {row[9].integer, row[10].integer};
        v.V = v.parts[0]->pts;
        if (!ring_of(w, row, v, rules.ring)) {
            out.hard.push_back("p" + d(pid) + " footprint or kit");
            continue;
        }
        const std::string kn = kinds()[static_cast<std::size_t>(plan_kind(w, row[2].integer) - 1)];
        const std::string P = "p" + d(pid);
        // 10: no street sample or bridge strictly inside a plot other than the square, or inside a lot row
        if (front) {
            for (std::size_t i = 0; i < v.parts.size(); ++i) {
                const Part* q = v.parts[i];
                if (!((q->kind == 7 && q->use != 10 && q->use != 16) || q->kind == 12 || (c056 && q->kind == 15))) continue;   // B-28: burial ground exempt
                const Box b = box_of(q->pts, 0);
                bool hit = false;
                for (std::size_t j = 0; j < v.parts.size() && !hit; ++j) {
                    const Part* l = v.parts[j];
                    if (!(l->kind == 6 || (l->kind == 5 && l->use >= 1 && l->use <= (c056 ? 7 : 6)))) continue;
                    for (const Pt s : v.S(l)) {
                        if (b.has(s) && strictly_in(q->pts, s)) {
                            out.hard.push_back("10: " + P + " part " + d(static_cast<I64>(i + 1)) + " (kind " + d(q->kind) + " use " + d(q->use) +
                                               ") holds a sample of part " + d(static_cast<I64>(j + 1)));
                            hit = true;
                            break;
                        }
                    }
                }
            }
        }
        // 11: fronting of plots of uses 11 to 15 and 17 to 27
        if (front) {
            for (std::size_t i = 0; i < v.parts.size(); ++i) {
                const Part* q = v.parts[i];
                if (q->kind == 7 && ((q->use >= 11 && q->use <= 15) || (q->use >= 17 && q->use <= (c056 ? 32 : 27))) && !part_fronts(v, i, fm, c056))
                    out.hard.push_back("11: " + P + " plot " + d(static_cast<I64>(i + 1)) + " (use " + d(q->use) + ") does not front");
            }
        }
        // 12: lot rows
        std::vector<std::size_t> rows;
        for (std::size_t i = 0; i < v.parts.size(); ++i) {
            if (v.parts[i]->kind == 12) rows.push_back(i);
            if (v.parts[i]->kind == 11) ++out.tunnels;
            if (v.parts[i]->kind == 5 && v.parts[i]->use == 6) ++out.access;
            if (v.parts[i]->kind == 7 && v.parts[i]->use != 16 && !all_built(v, v.parts[i]->pts)) ++out.below;
        }
        if (!rows.empty()) {
            std::set<Pt> reserved;   // sites of other settlements but battlefields, and this settlement's burial ground
            // integration: the burial ground's cell is its tomb's (the ref of the plot of use 16), not every tomb of the
            // settlement (a caster's tomb may lie at its tower; P6-08 5.4, the engine and the reference)
            I64 burial_tomb = -1;
            for (const Part* q : v.parts) {
                if (q->kind == 7 && q->use == 16) burial_tomb = q->ref;
            }
            for (const auto& s : w.sites) {
                if ((s[1] != 11 && s[4] != row[2].integer) || (s[1] == 13 && s[0] == burial_tomb)) reserved.insert({s[2], s[3]});
            }
            std::map<Pt, int> count;   // raster points strictly inside a plot (not the burial ground) or a lot row
            const auto raster = [&](const std::vector<Pt>& cs, auto&& fn) {
                const Box b = box_of(cs, 0);
                const I64 ys = v.C.second - 2 * floordiv(v.C.second - b.y0, 2), xs = v.C.first - 2 * floordiv(v.C.first - b.x0, 2);
                for (I64 y = ys; y <= b.y1; y += 2) {
                    for (I64 x = xs; x <= b.x1; x += 2) fn(Pt{x, y});
                }
            };
            for (const Part* q : v.parts) {
                if ((q->kind == 7 && q->use != 16) || (c056 && q->kind == 15)) raster(q->pts, [&](Pt p) {
                        if (strictly_in(q->pts, p)) ++count[p];
                    });
            }
            std::set<Pt> lot_pts;
            for (const std::size_t i : rows) {
                const Part* q = v.parts[i];
                ++out.lot_rows;
                out.lots += q->use;
                bool bad = false;
                raster(q->pts, [&](Pt p) {
                    if (strictly_in(q->pts, p)) {
                        ++count[p];
                        lot_pts.insert(p);
                    }
                    if (!bad && in_quad3(q->pts, p)) {
                        const I64 X = v.O.first + p.first, Y = v.O.second + p.second;
                        if (g.wet(X, Y) || reserved.count({floordiv(std::clamp<I64>(X, 0, 16 * w.n - 1), 16), floordiv(std::clamp<I64>(Y, 0, 16 * w.n - 1), 16)}) != 0U)
                            bad = true;
                    }
                });
                if (bad) out.hard.push_back("12: " + P + " lot row " + d(static_cast<I64>(i + 1)) + " on wet ground or a reserved cell");
                if (!part_fronts(v, i, fm, c056)) out.hard.push_back("12: " + P + " lot row " + d(static_cast<I64>(i + 1)) + " does not front its line");
                const bool below_row = c056 && q->ref >= 1 && q->ref <= static_cast<I64>(v.parts.size()) && v.parts[static_cast<std::size_t>(q->ref - 1)]->kind == 11;
                if (below_row) {   // P6-08c: corners in the footprint, no raster point built
                    bool out_v = false, built = false;
                    for (const Pt c : q->pts) out_v = out_v || !inside(v.V, v.C, c);
                    raster(q->pts, [&](Pt p) {
                        if (in_quad3(q->pts, p) && inside(v.Wr, v.C, p)) built = true;
                    });
                    if (out_v) out.hard.push_back("12: " + P + " below lot row " + d(static_cast<I64>(i + 1)) + " has a corner outside the footprint");
                    if (built) out.hard.push_back("12: " + P + " below lot row " + d(static_cast<I64>(i + 1)) + " has a built point");
                } else if (!all_built(v, q->pts)) {
                    out.hard.push_back("12: " + P + " lot row " + d(static_cast<I64>(i + 1)) + " has a corner not built");
                }
            }
            for (const Pt p : lot_pts) {
                if (count[p] >= 2) {
                    out.hard.push_back("12: " + P + " lot rows overlap at " + pt_text(p));
                    break;
                }
            }
        }
        // 13: floor and civic shortfall
        bool has_square = false;
        I64 civic = 0;
        for (const Part* q : v.parts) {
            if (q->kind != 7) continue;
            has_square = has_square || q->use == 10;
            if (q->use >= 17 && q->use <= 23) ++civic;
        }
        if (meta_int(w, "plans.square_floor_" + kn, 0) >= 6 && !has_square) ++out.floor_short;
        const auto kf = kit_by_race.find(row[3].integer);
        I64 listed = 0;
        if (kf != kit_by_race.end() && kf->second->size() > kit_col("civic")) {
            for (const I64 u : civic_of_blob((*kf->second)[kit_col("civic")].bytes)) listed += u != 0 ? 1 : 0;
        }
        out.civic_short += std::min(meta_int(w, "plans.civic_" + kn, 0), listed) - civic;
        // 14: tunnels inside or near the footprint; below plots with a tunnel chain to C
        for (std::size_t i = 0; i < v.parts.size(); ++i) {
            const Part* q = v.parts[i];
            if (q->kind == 11) {
                for (const Pt s : v.S(q)) {
                    if (!inside(v.V, v.C, s) && !near_boundary(v.V, s, true)) {
                        out.hard.push_back("14: " + P + " tunnel " + d(static_cast<I64>(i + 1)) + " leaves the footprint");
                        break;
                    }
                }
            }
            if (front && q->kind == 7 && q->use != 16 && !all_built(v, q->pts) && !part_fronts(v, i, fm, c056))
                out.hard.push_back("14: " + P + " below plot " + d(static_cast<I64>(i + 1)) + " has no tunnel chain to C");
        }
        // 15: the anchor in the footprint (a stored world does not show which plans were recentred: B-26)
        // P6-08c r4 L-C9: no exemption at 0.56.0 (the needle cap is undone when the anchor would fall outside)
        // P6-08c r5 10.16.4: 15 (i) binds sliver 0 and 5; a plan with sliver 1 to 4 has a link instead (15 (ii), p6_08c_checks)
        const bool r5_moved = row.size() > 23U && row[23].integer >= 1 && row[23].integer <= 4;
        if (!r5_moved && !inside(v.V, v.C, {0, 0}) && !near_boundary(v.V, {0, 0}, true))
            (c056 ? out.hard : out.soft).push_back("15: " + P + " footprint does not hold its anchor");
    }
    const I64 fmiss = meta_int(w, "plans.floor_missed", 0), cun = meta_int(w, "plans.civic_unplaced", 0), unr = meta_int(w, "plans.landmarks_unreached", 0);
    if (out.floor_short > fmiss) out.hard.push_back("13: " + d(out.floor_short) + " plans of a floor kind without a square, floor_missed " + d(fmiss));
    if (out.civic_short != cun) out.hard.push_back("13: civic shortfall " + d(out.civic_short) + ", civic_unplaced " + d(cun));
    if (front && unr != 0) out.hard.push_back("11: landmarks_unreached " + d(unr));
    (void)t;
    return out;
}

}  // namespace p608b_f
