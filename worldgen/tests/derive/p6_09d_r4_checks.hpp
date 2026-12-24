#pragma once

// P6-09d richer holds, revision r4 (docs/specs/p6-09d-richer-holds.md r4: 8.2 chained orthogonal joins, 7.4 a den's
// least depth): the test writer's checks, written from the spec and ported from the reference
// (worldgen/tests/reference/p6_09_structures_reference.py, the block "P6-09d r4"). Nothing here names the stage's API:
// the small rules of 8.2 (the anchor, the route and its corner, the walk, block(q), the stored points, the candidates of
// a round in key order and the rounds of a level on hand-made heads), the golden's `vector4` lines, and invariants 10
// (as amended), 17 and the row-visible part of 18 by an independent scan of a world's rows, with the counts RH15 (r4)
// asks for. Invariant 19 (the den bound) and the three-count hold_joins line are in p6_09d_r3_checks.hpp, which the scan
// of r3 shares. Readings of the spec are numbered T-n in the section "P6-09d r4" of docs/reviews/p6-09-tests-notes.md.
//
// Written without a compiler at hand (the tests notes say so): the first build of this file is integration's.

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09d_r3_checks.hpp"

namespace p609d_f {

// --- 8.2: the small rules ---------------------------------------------------------------------------------------------------------
inline I64 chain_sign(I64 v) { return (v > 0 ? 1 : 0) - (v < 0 ? 1 : 0); }
inline I64 chain_abs(I64 v) { return v < 0 ? -v : v; }
struct ChainRoute {
    I64 D = 0;
    bool corner = false;       // dx and dy both differ from 0
    Pt K = {0, 0};             // the corner K_c, when there is one
    std::vector<Pt> walk;      // q_0 = z .. q_D = n in unit steps
};
// 8.2 route (n, z, c): K0 = (z.x, n.y) when |dx| >= |dy|, else (n.x, z.y); K1 is the other.
inline ChainRoute chain_route(Pt n, Pt z, int c) {
    ChainRoute r;
    const I64 dx = z.first - n.first, dy = z.second - n.second;
    r.D = chain_abs(dx) + chain_abs(dy);
    if (dx != 0 && dy != 0) {
        const Pt a = {z.first, n.second}, b = {n.first, z.second};
        const Pt k0 = chain_abs(dx) >= chain_abs(dy) ? a : b, k1 = chain_abs(dx) >= chain_abs(dy) ? b : a;
        r.corner = true;
        r.K = c != 0 ? k1 : k0;
    }
    r.walk.push_back(z);
    std::vector<Pt> goals;
    if (r.corner) goals.push_back(r.K);
    goals.push_back(n);
    for (const Pt& goal : goals) {
        Pt at = r.walk.back();
        for (int guard = 0; guard < 100000 && at != goal; ++guard) {
            at.first += chain_sign(goal.first - at.first);
            at.second += chain_sign(goal.second - at.second);
            r.walk.push_back(at);
        }
    }
    return r;
}
// 8.2 anchor n(p, z): the hub's rectangle clamps z (r3's N); a gallery gives its nearer end point (the first on a tie);
// a hall gives its centroid.
inline Pt chain_anchor_hub(const Rect& hub, Pt z) { return join_point(z, hub); }
inline Pt chain_anchor_gallery(Pt first, Pt last, Pt z) {
    const I64 d0 = chain_abs(z.first - first.first) + chain_abs(z.second - first.second);
    const I64 d1 = chain_abs(z.first - last.first) + chain_abs(z.second - last.second);
    return d0 <= d1 ? first : last;
}
// 8.2 the stored points of a join that ended at q_i: q_i; the corner when it lies strictly between; z.
inline std::vector<Pt> chain_points(const ChainRoute& r, I64 i) {
    std::vector<Pt> pts = {r.walk.at(static_cast<std::size_t>(i))};
    if (r.corner) {
        const auto at = std::find(r.walk.begin(), r.walk.end(), r.K);
        const I64 k = static_cast<I64>(at - r.walk.begin());
        if (0 < k && k < i) pts.push_back(r.K);
    }
    pts.push_back(r.walk.at(0));
    return pts;
}
// The cover of a join from its stored points: the union of block(q) over its lattice points (8.2).
inline Cover chain_cover(const std::vector<Pt>& pts) {
    Cover out;
    for (const Pt& q : polyline_walk(pts)) {
        for (const Pt& c : chain_block(q)) out.insert(c);
    }
    return out;
}

// --- 8.2: the rounds of one hubbed level, on hand-made heads -------------------------------------------------------------------------
using Tok = std::array<I64, 3>;   // {0, 0, 0} the hub; {1, o, 0} the head o; {2, o, n} the row n of the gallery o
struct ChainHead {
    bool hall = false;
    std::vector<Pt> pts;          // a hall: its centroid; a gallery: its first and last point
    Cover cover;
    std::vector<Cover> rows;      // a gallery's dwelling rows
};
struct ChainJoin {
    I64 h = 0, e = 0, p = 0, c = 0, D = 0, i = 0;
    Tok a = {0, 0, 0};
    std::vector<Pt> pts;
    bool forced = false;
    I64 passed = 0;               // the rooms a forced join touches at a walk point strictly between its ends
};
using ChainCand = std::array<I64, 5>;   // the key (D, o(h), e, the position of p in P, c)
inline std::vector<Pt> chain_ends(const ChainHead& h) {
    if (h.pts.size() == 1U || h.pts.front() == h.pts.back()) return {h.pts.front()};
    return {h.pts.front(), h.pts.back()};
}
inline Pt chain_anchor_tok(const Rect& hub, const std::vector<ChainHead>& heads, const Tok& tok, Pt z) {
    if (tok[0] == 0) return chain_anchor_hub(hub, z);
    const ChainHead& h = heads.at(static_cast<std::size_t>(tok[1]));
    return h.hall ? h.pts.front() : chain_anchor_gallery(h.pts.front(), h.pts.back(), z);
}
// The candidates of a round in key order. P: the hub, then the joined heads in join order; unjoined: head indices.
inline std::vector<ChainCand> chain_candidates(const Rect& hub, const std::vector<ChainHead>& heads, const std::vector<Tok>& P, const std::vector<I64>& unjoined) {
    std::vector<ChainCand> out;
    for (const I64 o : unjoined) {
        const auto ends = chain_ends(heads.at(static_cast<std::size_t>(o)));
        for (std::size_t e = 0; e < ends.size(); ++e) {
            for (std::size_t pos = 0; pos < P.size(); ++pos) {
                const Pt n = chain_anchor_tok(hub, heads, P[pos], ends[e]);
                const I64 dx = ends[e].first - n.first, dy = ends[e].second - n.second;
                out.push_back({chain_abs(dx) + chain_abs(dy), o, static_cast<I64>(e), static_cast<I64>(pos), 0});
                if (dx != 0 && dy != 0) out.push_back({chain_abs(dx) + chain_abs(dy), o, static_cast<I64>(e), static_cast<I64>(pos), 1});
            }
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}
inline std::vector<ChainJoin> chain_level(const Rect& hub, const std::vector<ChainHead>& heads) {
    const Tok HUB = {0, 0, 0};
    std::map<Pt, std::vector<Tok>> cellmap;
    const auto put = [&cellmap](const Tok& tok, const Cover& cov) {
        for (const Pt& cl : cov) cellmap[cl].push_back(tok);
    };
    // the group of a token: the hub has none (-1); a head and its rows have the head's index
    const auto group = [](const Tok& tok) { return tok[0] == 0 ? I64{-1} : tok[1]; };
    put(HUB, rect_cover(hub));
    for (std::size_t o = 0; o < heads.size(); ++o) {
        put({1, static_cast<I64>(o), 0}, heads[o].cover);
        for (std::size_t n = 0; n < heads[o].rows.size(); ++n) put({2, static_cast<I64>(o), static_cast<I64>(n)}, heads[o].rows[n]);
    }
    std::vector<Tok> P = {HUB}, conn = {HUB};
    std::vector<I64> unjoined;
    for (std::size_t o = 0; o < heads.size(); ++o) unjoined.push_back(static_cast<I64>(o));
    const auto conn_at = [&conn](const Tok& tok) { return static_cast<I64>(std::find(conn.begin(), conn.end(), tok) - conn.begin()); };
    const auto is_conn = [&conn](const Tok& tok) { return std::find(conn.begin(), conn.end(), tok) != conn.end(); };
    const auto met = [&cellmap, &group](Pt q, I64 o) {
        std::vector<Tok> m;
        for (const Pt& cl : chain_block(q)) {
            const auto it = cellmap.find(cl);
            if (it == cellmap.end()) continue;
            for (const Tok& tok : it->second) {
                if (group(tok) != o && std::find(m.begin(), m.end(), tok) == m.end()) m.push_back(tok);
            }
        }
        return m;
    };
    struct Trial {
        I64 i = 0;
        Tok a = {0, 0, 0};
        ChainRoute route;
        std::vector<std::pair<I64, Tok>> seen;   // (walk index, an unconnected room a forced join read past)
    };
    const auto trial = [&](const ChainCand& cd, bool forced) -> std::optional<Trial> {
        const I64 o = cd[1];
        const Pt z = chain_ends(heads.at(static_cast<std::size_t>(o))).at(static_cast<std::size_t>(cd[2]));
        Trial t;
        t.route = chain_route(chain_anchor_tok(hub, heads, P.at(static_cast<std::size_t>(cd[3])), z), z, static_cast<int>(cd[4]));
        for (std::size_t i = 0; i < t.route.walk.size(); ++i) {
            std::vector<Tok> m = met(t.route.walk[i], o);
            if (forced) {
                std::vector<Tok> kept;
                for (const Tok& x : m) {
                    if (is_conn(x)) {
                        kept.push_back(x);
                    } else {
                        t.seen.push_back({static_cast<I64>(i), x});
                    }
                }
                m = kept;
            }
            if (m.empty()) continue;
            Tok best = m.front();
            for (const Tok& x : m) {
                if (!is_conn(x)) return std::nullopt;   // blocked: an unconnected room in the block
                if (conn_at(x) < conn_at(best)) best = x;
            }
            t.i = static_cast<I64>(i);
            t.a = best;
            return t;
        }
        t.i = t.route.D;                                 // no such i: the passage ends at n, and a = p
        t.a = P.at(static_cast<std::size_t>(cd[3]));
        return t;
    };
    std::vector<ChainJoin> out;
    for (int guard = 0; guard < 4096 && !unjoined.empty(); ++guard) {
        const auto cands = chain_candidates(hub, heads, P, unjoined);
        std::optional<Trial> got;
        ChainCand cd = cands.front();
        bool forced = false;
        for (const ChainCand& c : cands) {
            got = trial(c, false);
            if (got.has_value()) {
                cd = c;
                break;
            }
        }
        if (!got.has_value()) {   // no candidate is clear: the first in key order is forced
            cd = cands.front();
            forced = true;
            got = trial(cd, true);
        }
        ChainJoin j;
        j.D = cd[0];
        j.h = cd[1];
        j.e = cd[2];
        j.p = cd[3];
        j.c = cd[4];
        j.i = got->i;
        j.a = got->a;
        j.pts = chain_points(got->route, got->i);
        j.forced = forced;
        std::vector<Tok> passed;
        for (const auto& [at, x] : got->seen) {
            if (0 < at && at < got->i && std::find(passed.begin(), passed.end(), x) == passed.end()) passed.push_back(x);
        }
        j.passed = static_cast<I64>(passed.size());
        out.push_back(j);
        unjoined.erase(std::find(unjoined.begin(), unjoined.end(), j.h));
        P.push_back({1, j.h, 0});
        conn.push_back({1, j.h, 0});
        for (std::size_t n = 0; n < heads.at(static_cast<std::size_t>(j.h)).rows.size(); ++n) conn.push_back({2, j.h, static_cast<I64>(n)});
    }
    return out;
}

// --- 19.2: the golden's `vector4` lines, in the reference's order --------------------------------------------------------------------
inline const Rect& chain_hub() {
    static const Rect r = {-8, -8, 8, 8};
    return r;
}
inline ChainHead chain_hall(const Rect& rc, Pt centroid) {
    ChainHead h;
    h.hall = true;
    h.pts = {centroid};
    h.cover = rect_cover(rc);
    return h;
}
inline ChainHead chain_gallery(Pt a, Pt b, I64 width, const std::vector<Rect>& rows) {
    ChainHead h;
    h.pts = {a, b};
    h.cover = gallery_cover(a, b, width);
    for (const Rect& r : rows) h.rows.push_back(rect_cover(r));
    return h;
}
inline std::vector<std::pair<std::string, std::vector<ChainHead>>> chain_scenes() {
    return {
        {"tie_order", {chain_hall({20, -4, 28, 4}, {24, 0}), chain_hall({-28, -4, -20, 4}, {-24, 0}), chain_gallery({0, 20}, {0, 40}, 3, {})}},
        {"ends_at_row", {chain_gallery({-10, -20}, {48, -20}, 3, {{10, -28, 46, -22}}), chain_hall({20, -44, 28, -36}, {24, -40})}},
        {"forced", {chain_hall({26, -4, 34, 4}, {30, 0}), chain_gallery({44, 0}, {70, 0}, 3, {{15, -3, 21, 3}})}},
        {"waits", {chain_hall({26, -4, 34, 4}, {30, 0}), chain_hall({15, -2, 21, 70}, {18, 34})}},
        {"both_corners", {chain_hall({36, -34, 44, -26}, {40, -30}), chain_hall({36, -16, 90, -10}, {63, -13})}},
        {"doorway", {chain_hall({20, -4, 28, 4}, {24, 0}), chain_gallery({28, 4}, {50, 4}, 1, {{32, 6, 48, 12}})}},
        {"centroid_outside", {chain_hall({30, -10, 36, 10}, {42, 0}), chain_hall({45, -2, 49, 2}, {47, 0})}},
        {"far_end", {chain_hall({20, -4, 28, 4}, {24, 0}), chain_gallery({-24, -20}, {22, -20}, 3, {})}},
        {"three_side_by_side",
         {chain_gallery({20, -20}, {60, -20}, 3, {{24, -28, 56, -22}}), chain_gallery({20, 20}, {60, 20}, 3, {}), chain_gallery({20, 0}, {60, 0}, 3, {})}},
        {"zero_length_gallery", {chain_gallery({30, 0}, {30, 0}, 2, {}), chain_hall({40, -3, 46, 3}, {43, 0})}},
        {"no_heads", {}},
    };
}
inline std::string chain_pt(Pt q) { return d(q.first) + "," + d(q.second); }
inline std::string chain_pts_text(const std::vector<Pt>& pts, const char* sep) {
    std::string s;
    for (const Pt& q : pts) s += (s.empty() ? "" : sep) + chain_pt(q);
    return s;
}
inline std::string chain_tok_text(const Tok& t) { return t[0] == 0 ? std::string("hub") : t[0] == 1 ? "h" + d(t[1]) : "r" + d(t[1]) + "." + d(t[2]); }
inline std::string chain_join_text(const ChainJoin& j) {
    return "h=" + d(j.h) + " e=" + d(j.e) + " p=" + d(j.p) + " c=" + d(j.c) + " D=" + d(j.D) + " i=" + d(j.i) + " a=" + chain_tok_text(j.a) + " pts=" +
           chain_pts_text(j.pts, "/") + " forced=" + d(j.forced ? 1 : 0) + " passed=" + d(j.passed);
}
inline std::string chain_cands_text(const std::vector<ChainCand>& cs) {
    std::string s;
    for (const ChainCand& c : cs) s += (s.empty() ? "" : " ") + d(c[0]) + "," + d(c[1]) + "," + d(c[2]) + "," + d(c[3]) + "," + d(c[4]);
    return s.empty() ? std::string("-") : s;
}
// 7.4 step 6 (r4): the depth of a quarter room with the den bound (hold_den_deep_min in a rough hold, 1 in a hewn one);
// the bound is not capped by hold_row_deep_max.
inline Pt quarter_size_r4(I64 ref_long, I64 ref_deep, I64 u0, I64 u1, I64 deep_min) {
    return {std::max<I64>(2, (ref_long * (500 + u0)) / 1000), std::max<I64>(deep_min, (ref_deep * (600 + u1)) / 1000)};
}
inline std::vector<std::string> vectors4() {
    std::vector<std::string> out;
    struct G {
        std::string name;
        Pt A, B, z;
    };
    const std::vector<G> gs = {{"nearer_first", {0, 0}, {10, 0}, {2, 3}},      {"nearer_last", {0, 0}, {10, 0}, {9, -4}}, {"tie_first", {0, 0}, {10, 0}, {5, 7}},
                               {"tie_first_swapped", {10, 0}, {0, 0}, {5, 7}}, {"zero_length", {4, 4}, {4, 4}, {0, 0}},   {"negative", {-7, -3}, {-7, 12}, {-9, 5}}};
    for (const G& g : gs) {
        const Pt n = chain_anchor_gallery(g.A, g.B, g.z);
        out.push_back("anchor_gallery " + g.name + " A " + d(g.A.first) + " " + d(g.A.second) + " B " + d(g.B.first) + " " + d(g.B.second) + " z " + d(g.z.first) + " " +
                      d(g.z.second) + " : " + d(n.first) + " " + d(n.second));
    }
    out.push_back("anchor_hall c 7 -3 z 0 0 : 7 -3");   // a hall's anchor is its centroid, whatever z
    const std::vector<Pt> hub_zs = {{20, 3}, {-20, -30}, {0, 0}, {8, 8}, {9, -9}};
    for (const Pt& z : hub_zs) {
        const Pt n = chain_anchor_hub(chain_hub(), z);
        out.push_back("anchor_hub rect -8 -8 8 8 z " + d(z.first) + " " + d(z.second) + " : " + d(n.first) + " " + d(n.second));
    }
    const std::vector<Pt> ns = {{0, 0}, {10, -7}};
    const std::vector<Pt> ds = {{5, 3}, {5, -3}, {-5, 3}, {-5, -3}, {3, 5}, {3, -5}, {-3, 5}, {-3, -5}, {4, 4}, {4, -4}, {-4, 4}, {-4, -4}, {6, 0}, {0, -6}, {0, 0}};
    for (const Pt& n : ns) {
        for (const Pt& dd : ds) {
            const Pt z = {n.first + dd.first, n.second + dd.second};
            const ChainRoute r0 = chain_route(n, z, 0), r1 = chain_route(n, z, 1);
            out.push_back("corner n " + d(n.first) + " " + d(n.second) + " z " + d(z.first) + " " + d(z.second) + " : D " + d(r0.D) + " K0 " +
                          (r0.corner ? chain_pt(r0.K) : std::string("-")) + " K1 " + (r1.corner ? chain_pt(r1.K) : std::string("-")));
        }
    }
    struct W {
        std::string name;
        Pt n, z;
        int c;
    };
    const std::vector<W> ws = {{"one_leg", {2, 5}, {7, 5}, 0},     {"two_leg_k0", {0, 0}, {3, -2}, 0}, {"two_leg_k1", {0, 0}, {3, -2}, 1}, {"zero_length", {4, 4}, {4, 4}, 0},
                               {"tall_k0", {1, 1}, {-1, 4}, 0},    {"tall_k1", {1, 1}, {-1, 4}, 1},    {"square_k0", {-2, -2}, {0, 0}, 0}};
    for (const W& w : ws) {
        const ChainRoute r = chain_route(w.n, w.z, w.c);
        out.push_back("walk " + w.name + " n " + d(w.n.first) + " " + d(w.n.second) + " z " + d(w.z.first) + " " + d(w.z.second) + " c " + d(w.c) + " : " +
                      chain_pts_text(r.walk, " "));
    }
    const std::vector<Pt> bs = {{0, 0}, {-3, 2}, {5, -1}};
    for (const Pt& q : bs) {
        const auto b = chain_block(q);
        out.push_back("block " + d(q.first) + " " + d(q.second) + " : " + chain_pts_text(std::vector<Pt>(b.begin(), b.end()), " "));
    }
    const std::vector<std::pair<std::string, std::vector<Pt>>> covers = {{"two_leg", {{0, 0}, {4, 0}, {4, 3}}},
                                                                         {"one_leg", {{2, -3}, {2, 1}}},
                                                                         {"zero_length", {{4, 4}, {4, 4}}},
                                                                         {"negative", {{-5, -2}, {-5, -6}, {-1, -6}}},
                                                                         {"corner_only", {{3, 3}, {3, 3}, {6, 3}}}};
    for (const auto& [name, pts] : covers) {
        const Cover cov = chain_cover(pts);
        Cover un;
        for (std::size_t i = 1; i < pts.size(); ++i) {
            const Cover g = gallery_cover(pts[i - 1], pts[i], JOIN_WIDTH);
            un.insert(g.begin(), g.end());
        }
        out.push_back("join_cover4 " + name + " " + chain_pts_text(pts, "/") + " : " + d(static_cast<I64>(cov.size())) + " " + cells_text(cov) + " union_of_galleries " +
                      d(cov == un ? 1 : 0));
    }
    const std::vector<W> ps = {{"", {0, 0}, {6, -4}, 0}, {"", {0, 0}, {6, -4}, 1}, {"", {0, 0}, {0, 5}, 0}};
    for (const W& w : ps) {
        const ChainRoute r = chain_route(w.n, w.z, w.c);
        std::set<I64> at = {0, 1, 2, 4, 5, 6, 7, r.D};   // each index once, ascending, none past D
        for (const I64 i : at) {
            if (i > r.D) continue;
            out.push_back("points n " + d(w.n.first) + " " + d(w.n.second) + " z " + d(w.z.first) + " " + d(w.z.second) + " c " + d(w.c) + " i " + d(i) + " : " +
                          chain_pts_text(chain_points(r, i), "/"));
        }
    }
    for (const I64 dmin : {I64{1}, I64{2}, I64{4}}) {
        for (const I64 ref : {I64{1}, I64{2}, I64{7}}) {
            for (const I64 u1 : {I64{0}, I64{67}, I64{600}}) {
                out.push_back("den_depth min " + d(dmin) + " ref_deep " + d(ref) + " u1 " + d(u1) + " : " + d(quarter_size_r4(16, ref, 0, u1, dmin).second));
            }
        }
    }
    for (const auto& [name, heads] : chain_scenes()) {
        std::vector<I64> all;
        for (std::size_t o = 0; o < heads.size(); ++o) all.push_back(static_cast<I64>(o));
        out.push_back("candidates " + name + " round1 : " + chain_cands_text(chain_candidates(chain_hub(), heads, {Tok{0, 0, 0}}, all)));
        if (heads.size() >= 2U) {
            const std::vector<I64> rest(all.begin() + 1, all.end());
            out.push_back("candidates " + name + " after_head0 : " + chain_cands_text(chain_candidates(chain_hub(), heads, {Tok{0, 0, 0}, Tok{1, 0, 0}}, rest)));
        }
        std::string joins;
        for (const ChainJoin& j : chain_level(chain_hub(), heads)) joins += (joins.empty() ? "" : " ; ") + chain_join_text(j);
        out.push_back("chain " + name + " : " + (joins.empty() ? std::string("-") : joins));
    }
    return out;
}

// --- 17 (r4): invariants 10 (as amended), 17 and what the rows show of 18, by an independent scan --------------------------------------
// What RH15 (r4) counts: joins, those of hewn holds, passing joins (a join that, at a lattice point strictly between its
// two end points, has a block cell in the cover of a plan room or hub of its level that is neither its a nor of its b's
// group; T-24), joins from a hub, the longest join in metres, the most joins that leave one hub.
struct JoinStats {
    I64 joins = 0, joins_hewn = 0, passing = 0, passing_hewn = 0, from_hub = 0, longest = 0, hub_most = 0;
    I64 two_points = 0, three_points = 0, not_hub = 0;
    std::vector<std::string> passing_list;   // "x<structure> room <seq>"
};
// The scan. Each problem is one string that starts with `d10: ` or `d17: `. With hold_join_chain 0 (or cellars off)
// nothing is scanned and nothing counted: the r3 scan holds r3's joins.
inline std::vector<std::string> hold_invariants_r4(const HoldWorld& h, const Map& t, JoinStats* stats = nullptr) {
    using namespace col;
    using namespace hcol;
    std::vector<std::string> P;
    if (t.at("hold_rich") != 1 || !chain_on(t)) return P;
    const World& w = h.w;
    const auto lkind = level_kinds_of(w);
    JoinStats local;
    JoinStats& st = stats == nullptr ? local : *stats;
    for (const auto& entry : hold_rows(w)) {
        const I64 sid = entry.first;        // (no structured binding: the lambdas below capture these)
        const HoldRows& H = entry.second;
        const IRow& s = *H.s;
        const I64 plan = s[S_PLAN];
        const bool rough = s[S_SHAPE] == 2 || s[S_SHAPE] == 4;
        const std::string x = "x" + d(sid);
        const auto kind_of = [&h, plan](const IRow& r) { return r[R_PART] > 0 ? h.kind_of(plan, r[R_PART]) : I64{0}; };
        std::map<I64, const IRow*> hub_of;
        for (const IRow* r : H.rm) {
            const auto k = lkind.find({sid, (*r)[R_LEVEL]});
            if ((*r)[R_PART] == 0 && (*r)[R_ROLE] == 5 && (*r)[R_SEQ] != 1 && k != lkind.end() && k->second == 8) hub_of.emplace((*r)[R_LEVEL], r);
        }
        std::map<I64, Cover> covers;
        const auto cover = [&](const IRow& r) -> const Cover& {
            const auto it = covers.find(r[R_SEQ]);
            if (it != covers.end()) return it->second;
            return covers.emplace(r[R_SEQ], room_cover(h, plan, r)).first->second;
        };
        // the plan rooms of r's group: a hall alone; a gallery with its rows; a row with its gallery's group
        const auto group = [&](const IRow& r) {
            std::set<I64> g;
            const I64 k = kind_of(r);
            I64 gal = 0;
            if (k == 12) {
                const Part* p = h.part_of(plan, r[R_PART]);
                gal = p == nullptr ? 0 : p->ref;
            } else if (k == 11) {
                gal = r[R_PART];
            }
            if (gal == 0) return std::set<I64>{r[R_SEQ]};
            for (const IRow* o : H.rm) {
                if ((*o)[R_PART] <= 0) continue;
                const Part* p = h.part_of(plan, (*o)[R_PART]);
                if ((*o)[R_PART] == gal || (p != nullptr && p->kind == 12 && p->ref == gal)) g.insert((*o)[R_SEQ]);
            }
            return g;
        };
        const auto ends_of = [&](const IRow& r) {   // 8.2: a hall's centroid; a gallery's first and last point
            std::vector<Pt> e;
            const Part* p = r[R_PART] > 0 ? h.part_of(plan, r[R_PART]) : nullptr;
            if (p == nullptr || p->pts.empty()) return e;
            if (p->kind == 7) e.push_back(plot_centroid(p->pts));
            if (p->kind == 11) {
                e.push_back(p->pts.front());
                e.push_back(p->pts.back());
            }
            return e;
        };
        std::map<I64, I64> per_hub;
        for (const auto& [lv, hubp] : hub_of) {
            std::vector<const IRow*> level_rooms;
            for (const IRow* r : H.rm) {
                if ((*r)[R_LEVEL] == lv && (r == hubp || (*r)[R_PART] > 0)) level_rooms.push_back(r);
            }
            for (const IRow* rp : level_rooms) {
                const IRow& r = *rp;
                const I64 k = kind_of(r);
                if (k != 7 && k != 11) continue;   // a head: a sunk hall or gallery
                const std::string room = d(r[R_SEQ]);
                const auto tli = H.tl.find(r[R_SEQ]);
                const IRow* link = tli == H.tl.end() ? nullptr : H.lk[tli->second];
                if (link == nullptr || (*link)[L_KIND] != 3 || (*link)[L_LEVEL] != lv || (*link)[L_TO_LEVEL] != lv) {
                    P.push_back("d10: " + x + " sunk room " + room + " of a hubbed level has no join");
                    continue;
                }
                ++st.joins;
                st.joins_hewn += rough ? 0 : 1;
                const std::string& blob = w.points.at(H.lk_at[tli->second]);
                std::vector<Pt> pts;
                const auto dec = decode_points(blob);
                if (dec.has_value()) pts = *dec;
                const auto ai = H.by.find((*link)[L_A]);
                const IRow* a = ai == H.by.end() ? nullptr : ai->second;
                const std::set<I64> grp = group(r);
                // 17: a is a room of the level placed before b, the hub or a plan room, and not of b's own group
                if (a == nullptr || (*a)[R_LEVEL] != lv || (*a)[R_SEQ] >= r[R_SEQ] || !(a == hubp || (*a)[R_PART] > 0) || grp.count((*a)[R_SEQ]) != 0) {
                    P.push_back("d17: " + x + " the join of room " + room + " names room " + d((*link)[L_A]) + " as its a");
                    continue;
                }
                // 17: two or three points, no diagonal leg
                if (!chain_straight(pts)) {
                    P.push_back("d17: " + x + " the join of room " + room + " has " + d(static_cast<I64>(pts.size())) + " points or a diagonal leg");
                    continue;
                }
                st.two_points += pts.size() == 2U ? 1 : 0;
                st.three_points += pts.size() == 3U ? 1 : 0;
                // 17: the last point is an end of b
                const auto ends = ends_of(r);
                if (std::find(ends.begin(), ends.end(), pts.back()) == ends.end()) P.push_back("d17: " + x + " the join of room " + room + " does not end at an end of the room");
                // 17: the first point touches a's cover, or is a's anchor point (the "no such i" case of 8.2; T-23: also a
                // gallery whose cover does not reach its end point)
                bool touches = false;
                for (const Pt& c : chain_block(pts.front())) touches = touches || cover(*a).count(c) != 0;
                if (!touches) {
                    const auto anchors = ends_of(*a);
                    if (std::find(anchors.begin(), anchors.end(), pts.front()) == anchors.end())
                        P.push_back("d17: " + x + " the join of room " + room + " does not start at its a (room " + d((*a)[R_SEQ]) + ")");
                }
                // 8.2: a hall with several hall tunnels has a link for each, with the same a and the same points
                for (std::size_t i = 0; i < H.lk.size(); ++i) {
                    const IRow& y = *H.lk[i];
                    if (y[L_KIND] != 3 || y[L_B] != r[R_SEQ]) continue;
                    if (y[L_A] != (*link)[L_A] || w.points.at(H.lk_at[i]) != blob || y[L_LEVEL] != lv || y[L_TO_LEVEL] != lv)
                        P.push_back("d17: " + x + " the joins of room " + room + " differ (links " + d((*link)[L_SEQ]) + " and " + d(y[L_SEQ]) + ")");
                }
                // 18 by the rows: the rooms the join touches strictly between its two end points
                const auto walk = polyline_walk(pts);
                std::set<I64> hit;
                for (std::size_t i = 1; i + 1 < walk.size(); ++i) {
                    for (const IRow* o : level_rooms) {
                        if (grp.count((*o)[R_SEQ]) != 0 || hit.count((*o)[R_SEQ]) != 0) continue;
                        bool on = false;
                        for (const Pt& c : chain_block(walk[i])) on = on || cover(*o).count(c) != 0;
                        if (on) hit.insert((*o)[R_SEQ]);
                    }
                }
                if (hit.count((*a)[R_SEQ]) != 0) P.push_back("d17: " + x + " the join of room " + room + " runs on through its a (room " + d((*a)[R_SEQ]) + ")");
                hit.erase((*a)[R_SEQ]);
                if (!hit.empty()) {   // only a forced join may (18); the rows do not say which join was forced, so it is counted
                    ++st.passing;
                    st.passing_hewn += rough ? 0 : 1;
                    st.passing_list.push_back(x + " room " + room);
                }
                st.longest = std::max(st.longest, static_cast<I64>(walk.size()) - 1);
                if (a == hubp) {
                    ++st.from_hub;
                    ++per_hub[lv];
                } else {
                    ++st.not_hub;
                }
                // 10 as amended: reached from the hub by the a rooms of joins and the tree links of rows, on the level
                const IRow* at = rp;
                for (std::size_t steps = 0; at != nullptr && at != hubp && steps <= H.rm.size(); ++steps) {
                    const IRow* y = H.tree((*at)[R_SEQ]);
                    const auto up = y == nullptr || (*y)[L_LEVEL] != lv || (*y)[L_TO_LEVEL] != lv ? H.by.end() : H.by.find((*y)[L_A]);
                    at = up == H.by.end() || (*up->second)[R_LEVEL] != lv ? nullptr : up->second;
                }
                if (at != hubp) P.push_back("d10: " + x + " sunk room " + room + " is not reached from the hub of its level");
            }
        }
        for (const auto& [lv, n] : per_hub) st.hub_most = std::max(st.hub_most, n);
    }
    return P;
}

// The golden's `case <name> joins4 ...` line as (key, value) pairs: joins, from_hub, passing, passing_hewn, joins_hewn,
// forced (the reference's own rounds; the rows do not show it), longest, hub_most, dens, dens_two_steps_or_less,
// dens_under_two.
inline std::map<std::string, I64> golden_joins4(const std::string& name) {
    std::map<std::string, I64> out;
    const auto lines = hgolden_after("case " + name + " joins4 ");
    REQUIRE(lines.size() == 1U);
    const auto w = words(lines[0]);
    REQUIRE(w.size() % 2U == 0U);
    for (std::size_t i = 0; i + 1 < w.size(); i += 2) out[w[i]] = std::stoll(w[i + 1]);
    return out;
}
// RH13 (r4): the dens of a world: the added quarter rooms (role 6, no part) on hubbed levels of rough holds; those of
// two steps or less on their lesser side (4 m deep or less) and those under two steps (the hard floor: none).
struct DenStats {
    I64 dens = 0, shallow = 0, strip = 0;
};
inline DenStats den_stats(const HoldWorld& h) {
    using namespace col;
    using namespace hcol;
    DenStats n;
    const auto lkind = level_kinds_of(h.w);
    for (const auto& [sid, H] : hold_rows(h.w)) {
        if ((*H.s)[S_SHAPE] != 2 && (*H.s)[S_SHAPE] != 4) continue;
        std::set<I64> hubbed;
        for (const IRow* r : H.rm) {
            const auto k = lkind.find({sid, (*r)[R_LEVEL]});
            if ((*r)[R_PART] == 0 && (*r)[R_ROLE] == 5 && (*r)[R_SEQ] != 1 && k != lkind.end() && k->second == 8) hubbed.insert((*r)[R_LEVEL]);
        }
        for (const IRow* r : H.rm) {
            if ((*r)[R_PART] != 0 || (*r)[R_ROLE] != 6 || hubbed.count((*r)[R_LEVEL]) == 0) continue;
            const I64 side = std::min(((*r)[R_U1] - (*r)[R_U0]) / STEP_M, ((*r)[R_V1] - (*r)[R_V0]) / STEP_M);
            ++n.dens;
            n.shallow += side <= 2 ? 1 : 0;
            n.strip += side < 2 ? 1 : 0;
        }
    }
    return n;
}

}  // namespace p609d_f
