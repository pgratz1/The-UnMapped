#pragma once

// P6-09d richer holds, revision r3 (docs/specs/p6-09d-richer-holds.md r3: H7 to H10): the test writer's checks, written
// from the spec and ported from the reference (worldgen/tests/reference/p6_09_structures_reference.py, the block
// "P6-09d r3"). Nothing here names the stage's API: the small rules of 7.4 and 8.1 (the reach box, reach, len, the
// far-end slide, the hub shift, the den's half sizes, forms, turns, the reference sizes of a quarter room, the join
// point and cover), the golden's `vector3` lines, the nine report lines of spec 15 (r3) and the invariants 10 to 16 of
// spec 17 (r3) by an independent scan of a world's rows, and the `hold3` measures of spec 18.1. Readings of the spec are
// numbered T-n in the section "P6-09d r3" of docs/reviews/p6-09-tests-notes.md.
//
// Written without a compiler at hand (the tests notes say so): the first build of this file is integration's.

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09d_checks.hpp"

namespace p609d_f {

inline constexpr I64 JOIN_WIDTH = 2;   // 8.1: the width of a join's cover, a constant
inline constexpr I64 STEP_M = 2;       // P6-09 6: one step of a room is 2 m

// --- 7.4, 8.1: the small rules --------------------------------------------------------------------------------------------------
// 7.4 step 1: the eight shift directions D_g.
inline const std::array<Pt, 8>& hub_dirs() {
    static const std::array<Pt, 8> d8 = {{{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}}};
    return d8;
}
// 7.4: T = (Tf0, Tr0, Tf1, Tr1) in steps, from the stored rectangles (plan metres) of the rooms of level -1 carried into
// the local frame of the entrance `en` (r3 T-2: the four corners are carried, the least local metre is halved downwards
// and the greatest upwards).
inline Rect reach_box(Pt en, int facing, const std::vector<Rect>& rects) {
    const auto fr = frame(facing);
    const Pt F = fr.first, R = fr.second;
    bool any = false;
    I64 f0 = 0, f1 = 0, r0 = 0, r1 = 0;
    for (const Rect& rc : rects) {
        for (const I64 u : {rc[0], rc[2]}) {
            for (const I64 v : {rc[1], rc[3]}) {
                const I64 f = (u - en.first) * F.first + (v - en.second) * F.second;
                const I64 r = (u - en.first) * R.first + (v - en.second) * R.second;
                if (!any) {
                    f0 = f1 = f;
                    r0 = r1 = r;
                    any = true;
                }
                f0 = std::min(f0, f);
                f1 = std::max(f1, f);
                r0 = std::min(r0, r);
                r1 = std::max(r1, r);
            }
        }
    }
    return {fdiv(f0, 2), fdiv(r0, 2), fdiv(f1 + 1, 2), fdiv(r1 + 1, 2)};
}
// 7.4: how far the hall level runs on beyond the wall of the step rectangle p on side delta (0 +f, 1 +r, 2 -f, 3 -r).
inline I64 reach(const Rect& T, const Rect& p, int delta) {
    const I64 e = delta == 0 ? T[2] - p[2] : (delta == 2 ? p[0] - T[0] : (delta == 1 ? T[3] - p[3] : p[1] - T[1]));
    return std::max<I64>(0, e);
}
// 7.4 len, with the drawn per mille pm.
inline I64 hold_len(const Map& t, I64 e, I64 pm, I64 base) {
    return std::min(t.at("hold_leg_max"), std::max(base, fdiv(fdiv(e * t.at("hold_reach_permille"), 1000) * pm, 1000)));
}
// 7.4: the slide of a leg attached at the far end of a leg of `length` steps that runs in direction dp.
inline I64 far_end_slide(I64 length, int dp) { return (dp == 0 || dp == 1) ? length - 1 : 0; }
// 7.4 step 1: W_k = B + s x D_g.
inline Pt hub_shift(Pt base, int g, I64 s) {
    const Pt dg = hub_dirs().at(static_cast<std::size_t>(g));
    return {base.first + s * dg.first, base.second + s * dg.second};
}
// 7.4 step 2: a half size of a rough hold's hub (u3 = pick(draw, 3)) and of a hewn hold's.
inline I64 den_half(I64 cap, I64 hs, I64 u3) { return std::min(cap, std::max<I64>(1, hs - 1 + u3)); }
inline I64 hewn_half(I64 cap, I64 hs, bool big) { return std::min(cap, hs + (big ? 1 : 0)); }
// 7.4 step 3: the two forms of a hewn hold (1 cross, 2 spine) and of a rough one (3 burrow, 4 run); the form of the next
// hubbed population level is the other of its pair.
inline Pt form_list(bool rough) { return rough ? Pt{3, 4} : Pt{1, 2}; }
inline I64 other_form(I64 form) { return form == 1 ? 2 : (form == 2 ? 1 : (form == 3 ? 4 : 3)); }
// 7.4 step 4: turn_j by the reaches on the two sides of leg 1; u2 = pick(draw, 2), used when they are equal.
inline int turn_dir(int side, I64 e_plus, I64 e_minus, I64 u2) {
    if (e_plus > e_minus) return (side + 1) % 4;
    if (e_plus < e_minus) return (side + 3) % 4;
    return static_cast<int>((side + 1 + 2 * u2) % 4);
}
// 7.4 step 5: (ref_long, ref_deep) in steps from the stored rectangles of the roomed lot rows; kit_long and kit_deep are
// the kit's sizes in steps, used by a hold with no roomed row.
inline Pt row_refs(const Map& t, const std::vector<Rect>& rows, I64 kit_long, I64 kit_deep) {
    if (rows.empty()) return {std::min(t.at("hold_row_long_max"), kit_long), std::min(t.at("hold_row_deep_max"), kit_deep)};
    std::vector<I64> lg, sh;
    for (const Rect& r : rows) {
        lg.push_back(std::max(r[2] - r[0], r[3] - r[1]));
        sh.push_back(std::min(r[2] - r[0], r[3] - r[1]));
    }
    return {std::min(t.at("hold_row_long_max"), std::max<I64>(2, (lower_median(lg) + 1) / 2)),
            std::min(t.at("hold_row_deep_max"), std::max<I64>(1, (lower_median(sh) + 1) / 2))};
}
// 7.4 step 6: (a, d) with u0 = pick(draw, 701) and u1 = pick(draw, 601).
inline Pt quarter_size(I64 ref_long, I64 ref_deep, I64 u0, I64 u1) {
    return {std::max<I64>(2, (ref_long * (500 + u0)) / 1000), std::max<I64>(1, (ref_deep * (600 + u1)) / 1000)};
}
// 8.1: N, the point of the stored rectangle [u0, u1] x [v0, v1] nearest to Z; the cover of the join from N to Z.
inline Pt join_point(Pt Z, const Rect& rc) { return {std::min(std::max(Z.first, rc[0]), rc[2]), std::min(std::max(Z.second, rc[1]), rc[3])}; }
inline Cover join_cover(Pt N, Pt Z) { return gallery_cover(N, Z, JOIN_WIDTH); }
// 8.2 (r4): block(q), the four cells that touch the lattice point q; the lattice points of an axis-parallel polyline from
// its first point to its last; a join's stored points are two or three with no diagonal leg (invariant 17).
inline std::array<Pt, 4> chain_block(Pt q) { return {{{q.first - 1, q.second - 1}, {q.first, q.second - 1}, {q.first - 1, q.second}, {q.first, q.second}}}; }
inline std::vector<Pt> polyline_walk(const std::vector<Pt>& pts) {
    std::vector<Pt> walk;
    if (pts.empty()) return walk;
    walk.push_back(pts[0]);
    for (std::size_t i = 1; i < pts.size(); ++i) {
        Pt at = walk.back();
        for (int guard = 0; guard < 100000 && at != pts[i]; ++guard) {
            at.first += (pts[i].first > at.first ? 1 : 0) - (pts[i].first < at.first ? 1 : 0);
            at.second += (pts[i].second > at.second ? 1 : 0) - (pts[i].second < at.second ? 1 : 0);
            walk.push_back(at);
        }
    }
    return walk;
}
inline bool chain_straight(const std::vector<Pt>& pts) {
    if (pts.size() != 2U && pts.size() != 3U) return false;
    for (std::size_t i = 1; i < pts.size(); ++i) {
        if (pts[i - 1].first != pts[i].first && pts[i - 1].second != pts[i].second) return false;
    }
    return true;
}
// (r4) with hold_join_chain 1 and cellars on, the joins are those of 8.2: the r3 checks of a join do not apply.
inline bool chain_on(const Map& t) {
    const auto c = t.find("hold_join_chain");
    return t.at("hold_cellars") == 1 && c != t.end() && c->second == 1;
}
inline I64 den_deep_min(const Map& t) {
    const auto c = t.find("hold_den_deep_min");
    return c == t.end() ? I64{1} : c->second;
}
// The middle of a plot's four corners (P6-09 6: rounded half up on each axis).
inline Pt plot_centroid(const std::vector<Pt>& pts) {
    I64 sx = 0, sy = 0;
    for (const Pt& p : pts) {
        sx += p.first;
        sy += p.second;
    }
    return {rnd(sx, 4), rnd(sy, 4)};
}

// The golden's `vector3` lines other than the keyed draws, in the reference's order.
inline std::vector<std::string> vectors3() {
    std::vector<std::string> out;
    const auto sp = [](const std::vector<I64>& v) {
        std::string s;
        for (const I64 x : v) s += (s.empty() ? "" : " ") + d(x);
        return s;
    };
    const auto rects_text = [](const std::vector<Rect>& rs) {
        std::string s;
        for (const Rect& r : rs) s += (s.empty() ? "" : " ") + d(r[0]) + "," + d(r[1]) + "," + d(r[2]) + "," + d(r[3]);
        return s.empty() ? std::string("-") : s;
    };
    struct Box {
        std::string name;
        Pt en;
        std::vector<Rect> rects;
    };
    const std::vector<Box> boxes = {{"odd_negative", {3, -5}, {{-11, -9, 7, 4}, {9, -3, 20, 1}}},
                                    {"one_room", {0, 0}, {{-10, -10, 10, 10}}},
                                    {"offset", {-7, 2}, {{-30, -1, -9, 13}, {-3, -17, 8, 5}, {1, 9, 2, 40}}}};
    for (const Box& b : boxes) {
        for (int facing = 0; facing < 4; ++facing) {
            const Rect T = reach_box(b.en, facing, b.rects);
            out.push_back("reach_box " + b.name + " facing " + d(facing) + " en " + d(b.en.first) + " " + d(b.en.second) + " rects " + rects_text(b.rects) + " : " +
                          sp({T[0], T[1], T[2], T[3]}));
        }
    }
    const Rect T = {-10, -6, 12, 9};
    const std::vector<std::pair<std::string, Rect>> ps = {{"inside", {-2, -2, 2, 2}}, {"on_edge", {-10, -6, 12, 9}}, {"outside", {-14, -9, 15, 11}},
                                                          {"corner", {10, 7, 14, 12}}, {"leg", {2, 0, 9, 1}}};
    for (const auto& [name, p] : ps) {
        out.push_back("reach " + name + " T " + sp({T[0], T[1], T[2], T[3]}) + " p " + sp({p[0], p[1], p[2], p[3]}) + " : " +
                      sp({reach(T, p, 0), reach(T, p, 1), reach(T, p, 2), reach(T, p, 3)}));
    }
    Map t = absent_060();
    const std::vector<Pt> pm_base = {{300, 2}, {700, 6}, {1000, 19}, {1000, 64}};
    for (const I64 e : {I64{0}, I64{1}, I64{20}, I64{4097}}) {
        for (const I64 rp : {I64{500}, I64{1000}, I64{1500}}) {
            for (const Pt& pb : pm_base) {
                Map tt = t;
                tt["hold_reach_permille"] = rp;
                out.push_back("len e " + d(e) + " reach_permille " + d(rp) + " pm " + d(pb.first) + " base " + d(pb.second) + " leg_max 40 : " + d(hold_len(tt, e, pb.first, pb.second)));
            }
        }
    }
    const std::vector<Pt> e_base = {{4097, 2}, {20, 2}, {3, 70}};
    for (const I64 mx : {I64{8}, I64{64}}) {
        for (const Pt& eb : e_base) {
            Map tt = t;
            tt["hold_leg_max"] = mx;
            out.push_back("len e " + d(eb.first) + " reach_permille 1000 pm 1000 base " + d(eb.second) + " leg_max " + d(mx) + " : " + d(hold_len(tt, eb.first, 1000, eb.second)));
        }
    }
    for (const I64 length : {I64{2}, I64{7}}) {
        for (int dp = 0; dp < 4; ++dp) out.push_back("far_end length " + d(length) + " dir " + d(dp) + " : " + d(far_end_slide(length, dp)));
    }
    for (int g = 0; g < 8; ++g) {
        for (const I64 s : {I64{0}, I64{5}, I64{10}, I64{16}}) {
            const Pt w = hub_shift({3, -4}, g, s);
            out.push_back("hub_shift base 3 -4 dir " + d(g) + " steps " + d(s) + " : " + d(w.first) + " " + d(w.second));
        }
    }
    const std::vector<Pt> caps = {{1, 1}, {5, 1}, {5, 3}, {3, 3}, {7, 6}, {2, 4}};
    for (const Pt& c : caps) {
        out.push_back("den_half cap " + d(c.first) + " hs " + d(c.second) + " : " + sp({den_half(c.first, c.second, 0), den_half(c.first, c.second, 1), den_half(c.first, c.second, 2)}) +
                      " hewn " + d(hewn_half(c.first, c.second, false)) + " " + d(hewn_half(c.first, c.second, true)));
    }
    for (const I64 f : {I64{1}, I64{2}, I64{3}, I64{4}}) out.push_back("other_form " + d(f) + " : " + d(other_form(f)));
    out.push_back("form_list hewn " + d(form_list(false).first) + " " + d(form_list(false).second) + " rough " + d(form_list(true).first) + " " + d(form_list(true).second));
    const std::vector<Pt> es = {{5, 2}, {2, 5}, {4, 4}, {0, 0}};
    for (int side = 0; side < 4; ++side) {
        for (const Pt& e : es) {
            out.push_back("turn side " + d(side) + " e_plus " + d(e.first) + " e_minus " + d(e.second) + " : " + d(turn_dir(side, e.first, e.second, 0)) + " " +
                          d(turn_dir(side, e.first, e.second, 1)));
        }
    }
    for (int t0 = 0; t0 < 4; ++t0) out.push_back("turn_arm1 turn0 " + d(t0) + " : " + d((t0 + 2) % 4));   // 7.4 step 4: arm 1 turns the other way
    const std::vector<std::vector<I64>> meds = {{7}, {4, 9}, {9, 4}, {5, 1, 12, 3, 8}, {2, 2, 2, 2, 2}};
    for (const auto& xs : meds) out.push_back("lower_median " + sp(xs) + " : " + d(lower_median(xs)));
    const std::vector<std::pair<std::string, std::vector<Rect>>> rowsets = {
        {"none", {}}, {"one", {{0, 0, 26, 6}}}, {"tall", {{5, 5, 11, 31}}}, {"big", {{0, 0, 90, 40}, {0, 0, 60, 20}}}, {"tiny", {{0, 0, 1, 1}}},
        {"five", {{0, 0, 20, 10}, {0, 0, 28, 7}, {0, 0, 6, 26}, {0, 0, 13, 9}, {0, 0, 40, 12}}}};
    const std::vector<Pt> maxes = {{16, 6}, {2, 1}, {32, 16}}, kits = {{9, 2}, {40, 30}};
    for (const auto& [name, rows] : rowsets) {
        for (const Pt& m : maxes) {
            for (const Pt& k : kits) {
                Map tt = t;
                tt["hold_row_long_max"] = m.first;
                tt["hold_row_deep_max"] = m.second;
                const Pt r = row_refs(tt, rows, k.first, k.second);
                out.push_back("row_refs " + name + " rows " + rects_text(rows) + " long_max " + d(m.first) + " deep_max " + d(m.second) + " kit " + d(k.first) + " " + d(k.second) +
                              " : " + d(r.first) + " " + d(r.second));
            }
        }
    }
    const std::vector<Pt> refs = {{16, 6}, {2, 1}, {9, 3}, {32, 16}, {13, 5}}, draws = {{0, 0}, {700, 600}, {350, 300}};
    for (const Pt& r : refs) {
        for (const Pt& u : draws) {
            const Pt q = quarter_size(r.first, r.second, u.first, u.second);
            out.push_back("quarter_size ref " + d(r.first) + " " + d(r.second) + " draws " + d(u.first) + " " + d(u.second) + " : " + d(q.first) + " " + d(q.second) + " half " +
                          d(std::max<I64>(2, q.first / 2)) + " cut3 " + d(std::min<I64>(q.first, 3)));
        }
    }
    const Rect rc = {10, 20, 18, 26};
    const std::vector<std::pair<std::string, Pt>> zs = {{"west", {2, 23}},      {"east", {30, 22}},      {"north", {14, 5}},      {"south", {12, 40}},
                                                        {"inside", {13, 24}},   {"corner_nw", {0, 0}},   {"corner_se", {25, 31}}, {"corner_ne", {19, 19}},
                                                        {"corner_sw", {9, 27}}, {"on_far_edge", {18, 26}}, {"on_near_edge", {10, 20}}};
    for (const auto& [name, Z] : zs) {
        const Pt N = join_point(Z, rc);
        out.push_back("join_point " + name + " rect 10 20 18 26 Z " + d(Z.first) + " " + d(Z.second) + " : " + d(N.first) + " " + d(N.second));
    }
    struct Join {
        std::string name;
        Pt N, Z;
    };
    const std::vector<Join> joins = {{"zero_length", {4, 4}, {4, 4}}, {"along_y", {4, 4}, {4, 7}}, {"skew", {0, 0}, {3, 2}}};
    for (const Join& j : joins) {
        const Cover cs = join_cover(j.N, j.Z);
        out.push_back("join_cover " + j.name + " " + sp({j.N.first, j.N.second, j.Z.first, j.Z.second}) + " : " + d(static_cast<I64>(cs.size())) + " " + cells_text(cs));
    }
    return out;
}

// --- a world's holds, hold by hold ------------------------------------------------------------------------------------------------
namespace icol {
inline constexpr std::size_t I_SEQ = 1, I_ROOM = 2, I_KIND = 3, I_REF = 4;                 // structure_item
inline constexpr std::size_t X_SITE = 0, X_STRUCTURE = 1, X_ROLE = 2, X_PLAN = 3, X_PART = 4;   // structure_site
}  // namespace icol
struct HoldRows {
    const IRow* s = nullptr;
    std::vector<const IRow*> rm, lk, it;
    std::vector<std::size_t> lk_at;      // the row of each link in World::links (its blob is World::points at that row)
    std::map<I64, const IRow*> by;       // room seq -> room
    std::map<I64, std::size_t> tl;       // room seq -> its tree link, an index into lk: the first link, not the entrance
                                         // (kind 1) or a burrow (kind 8), with a != b and both set, whose b it is
    const IRow* tree(I64 room) const {
        const auto t = tl.find(room);
        return t == tl.end() ? nullptr : lk[t->second];
    }
    I64 state_of(I64 room) const {
        const auto r = by.find(room);
        return r == by.end() ? 0 : (*r->second)[col::R_STATE];
    }
    // the ways that read as blocked: a tree link of state 3 between two rooms that are not collapsed (15 r3)
    I64 blocked_ways() const {
        I64 n = 0;
        for (const auto& [b, at] : tl) {
            const IRow& x = *lk[at];
            n += x[col::L_STATE] == 3 && state_of(x[col::L_A]) != 2 && state_of(b) != 2 ? 1 : 0;
        }
        return n;
    }
};
inline std::map<I64, HoldRows> hold_rows(const World& w) {
    using namespace col;
    std::map<I64, HoldRows> out;
    for (const IRow& s : w.st) {
        if (s[S_TYPE] == 13) out[s[S_ID]].s = &s;
    }
    for (const IRow& r : w.rooms) {
        const auto h = out.find(r[0]);
        if (h == out.end()) continue;
        h->second.rm.push_back(&r);
        h->second.by[r[R_SEQ]] = &r;
    }
    for (std::size_t i = 0; i < w.links.size(); ++i) {
        const IRow& x = w.links[i];
        const auto h = out.find(x[0]);
        if (h == out.end()) continue;
        HoldRows& H = h->second;
        if (x[L_KIND] != 1 && x[L_KIND] != 8 && x[L_A] != 0 && x[L_B] != 0 && x[L_A] != x[L_B] && !H.tl.count(x[L_B])) H.tl[x[L_B]] = H.lk.size();
        H.lk.push_back(&x);
        H.lk_at.push_back(i);
    }
    for (const IRow& x : w.items) {
        const auto h = out.find(x[0]);
        if (h != out.end()) h->second.it.push_back(&x);
    }
    return out;
}
inline std::map<std::pair<I64, I64>, I64> level_kinds_of(const World& w) {
    std::map<std::pair<I64, I64>, I64> lkind;
    for (const IRow& l : w.levels) lkind[{l[0], l[hcol::LV_LEVEL]}] = l[hcol::LV_KIND];
    return lkind;
}
inline bool is_leg_off_leg(const HoldRows& H, const IRow& r) {   // an added leg whose tree link starts at an added leg: a turn (15 r3)
    using namespace col;
    if (r[R_ROLE] != 16 || r[R_PART] != 0) return false;
    const IRow* x = H.tree(r[R_SEQ]);
    if (x == nullptr) return false;
    const auto a = H.by.find((*x)[L_A]);
    return a != H.by.end() && (*a->second)[R_ROLE] == 16 && (*a->second)[R_PART] == 0;
}

// --- 15 (r3): the nine report lines, from the rows (lead ruling L-38: the header stays v19) ---------------------------------------
// hold_rooms (its fourth count every added leg, its fifth the added rooms of roles 6, 2 and 8), hold_levels, hold_fit,
// hold_rooms_p50, hold_wear = damaged plan / collapsed added / collapsed plan / blocked ways, then hold_shape = hubbed
// quarter levels / of them with a turn / cellar levels, hold_joins = hold_joined / sunk plan rooms hung from room 1,
// (r4: and the joined heads whose join's a is not a hub),
// hold_breaks = holds of decay 2 or more / of them with a collapsed room or a blocked way / hold_wear_floor, and
// hold_items = holds with an item / copies and chronicles / hold_strongrooms.
inline std::vector<std::string> hold_report_lines_r3(const HoldWorld& h) {
    using namespace col;
    using namespace hcol;
    const World& w = h.w;
    std::vector<std::string> out = hold_report_lines(h);
    const auto lkind = level_kinds_of(w);
    const auto kind_at = [&lkind](I64 sid, I64 lv) {
        const auto it = lkind.find({sid, lv});
        return it == lkind.end() ? I64{0} : it->second;
    };
    I64 plan_c = 0, added_c = 0, blocked = 0, hubbed = 0, turned = 0, from1 = 0, fallen = 0, broken = 0, legs = 0, others = 0, with_item = 0, copies = 0, nothub = 0;
    for (const auto& [sid, H] : hold_rows(w)) {
        const I64 ways = H.blocked_ways();
        blocked += ways;
        std::vector<const IRow*> added;
        bool any_collapsed = false;
        for (const IRow* r : H.rm) {
            any_collapsed = any_collapsed || (*r)[R_STATE] == 2;
            plan_c += (*r)[R_PART] > 0 && (*r)[R_STATE] == 2 ? 1 : 0;
            const I64 k = kind_at(sid, (*r)[R_LEVEL]);
            if ((*r)[R_PART] == 0 && (*r)[R_SEQ] != 1 && (k == 7 || k == 8)) added.push_back(r);
            const IRow* x = H.tree((*r)[R_SEQ]);
            from1 += (*r)[R_PART] > 0 && (*r)[R_LEVEL] < -1 && x != nullptr && (*x)[L_A] == 1 ? 1 : 0;
            if ((*r)[R_PART] > 0 && x != nullptr && (*x)[L_KIND] == 3) {   // 15 (r4): a joined head whose join's a is not a hub
                const auto a = H.by.find((*x)[L_A]);
                const bool hub = a != H.by.end() && (*a->second)[R_ROLE] == 5 && (*a->second)[R_PART] == 0 && kind_at(sid, (*a->second)[R_LEVEL]) == 8;
                nothub += hub ? 0 : 1;
            }
        }
        std::set<I64> hub_levels;
        for (const IRow* r : added) {
            legs += (*r)[R_ROLE] == 16 ? 1 : 0;
            others += ((*r)[R_ROLE] == 6 || (*r)[R_ROLE] == 2 || (*r)[R_ROLE] == 8) ? 1 : 0;
            added_c += (*r)[R_STATE] == 2 ? 1 : 0;
            if ((*r)[R_ROLE] == 5 && kind_at(sid, (*r)[R_LEVEL]) == 8) hub_levels.insert((*r)[R_LEVEL]);
        }
        for (const I64 lv : hub_levels) {
            ++hubbed;
            bool turn = false;
            for (const IRow* r : added) turn = turn || ((*r)[R_LEVEL] == lv && is_leg_off_leg(H, *r));
            turned += turn ? 1 : 0;
        }
        if ((*H.s)[S_DECAY] >= 2) {
            ++fallen;
            broken += (ways > 0 || any_collapsed) ? 1 : 0;
        }
        with_item += H.it.empty() ? 0 : 1;
        for (const IRow* x : H.it) copies += ((*x)[icol::I_KIND] == 4 || (*x)[icol::I_KIND] == 5) ? 1 : 0;
    }
    REQUIRE(out.size() == 5U);
    const auto r2_rooms = p608d_f::ints_of(out[0].substr(out[0].find(" = ") + 3));
    REQUIRE(r2_rooms.size() == 5U);
    out[0] = "hold_rooms = " + joined({r2_rooms[0], r2_rooms[1], r2_rooms[2], legs, others});
    out[4] += "/" + joined({plan_c, blocked});
    static_cast<void>(added_c);   // r2's second count of hold_wear is this count (kept by hold_report_lines)
    out.push_back("hold_shape = " + joined({hubbed, turned, w.meta_int("structures.hold_cellar_levels")}));
    out.push_back("hold_joins = " + joined({w.meta_int("structures.hold_joined"), from1, nothub}));   // 15 (r4): three counts
    out.push_back("hold_breaks = " + joined({fallen, broken, w.meta_int("structures.hold_wear_floor")}));
    out.push_back("hold_items = " + joined({with_item, copies, w.meta_int("structures.hold_strongrooms")}));
    return out;
}

// --- 9.2: the copies and chronicles a hold must hold, from the earlier tables ------------------------------------------------------
struct HoldKeep {
    std::map<I64, std::vector<I64>> books, chron;                  // site -> spellbook ids, chronicle ids (site > 0)
    std::map<I64, std::vector<I64>> sbooks;                        // settlement -> spellbook ids with site 0
    std::map<I64, std::vector<std::pair<I64, I64>>> schron;        // settlement -> (chronicle id, site)
};
inline HoldKeep load_hold_keep(const std::string& path) {
    HoldKeep k;
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    // spellbook (id, book, place, state, site, settlement, from_site, event)
    for (const Cells& c : table(opened.value(), "spellbook")) {
        const I64 id = c.at(0).integer, site = c.at(4).integer, settlement = c.at(5).integer;
        if (site > 0) k.books[site].push_back(id);
        if (site == 0 && settlement > 0) k.sbooks[settlement].push_back(id);
    }
    // chronicle (id, kind, subject_type, subject, from_year, to_year, events, state, site, settlement, from_site, event)
    for (const Cells& c : table(opened.value(), "chronicle")) {
        const I64 id = c.at(0).integer, site = c.at(8).integer, settlement = c.at(9).integer;
        if (site > 0) k.chron[site].push_back(id);
        if (settlement > 0) k.schron[settlement].emplace_back(id, site);
    }
    for (auto* m : {&k.books, &k.chron, &k.sbooks}) {
        for (auto& [key, v] : *m) std::sort(v.begin(), v.end());
    }
    for (auto& [key, v] : k.schron) std::sort(v.begin(), v.end());
    return k;
}
// The (kind, ref) of 9.2 items 1 and 2 for a hold, each once, in the order of 9.2 (T-17: "a site of u" is a site whose
// settlement is u and whose role in structure_site is 4, a plain ruin).
inline std::vector<Pt> hold_items_expected(const World& w, const HoldKeep& k, const HoldRows& H) {
    using namespace col;
    using namespace icol;
    const I64 plan = (*H.s)[S_PLAN], owner = (*H.s)[S_OWNER];
    std::set<I64> parts;
    for (const IRow* r : H.rm) {
        if ((*r)[R_PART] > 0) parts.insert((*r)[R_PART]);
    }
    std::map<I64, const IRow*> role;
    for (const IRow& r : w.sites) role[r[X_SITE]] = &r;
    std::vector<Pt> out;
    const auto add = [&out](Pt e) {
        if (std::find(out.begin(), out.end(), e) == out.end()) out.push_back(e);
    };
    for (const auto& [site, row] : w.site) {   // ascending site id
        const auto r = role.find(site);
        if (r == role.end() || (*r->second)[X_ROLE] != 3 || (*r->second)[X_PLAN] != plan || !parts.count((*r->second)[X_PART])) continue;
        const auto b = k.books.find(site);
        if (b != k.books.end()) {
            for (const I64 id : b->second) add({4, id});
        }
        const auto c = k.chron.find(site);
        if (c != k.chron.end()) {
            for (const I64 id : c->second) add({5, id});
        }
    }
    const auto sb = k.sbooks.find(owner);
    if (sb != k.sbooks.end()) {
        for (const I64 id : sb->second) add({4, id});
    }
    const auto sc = k.schron.find(owner);
    if (sc != k.schron.end()) {
        for (const auto& [id, site] : sc->second) {
            bool ok = site == 0;
            if (!ok) {
                const auto r = role.find(site);
                const auto srow = w.site.find(site);
                ok = r != role.end() && (*r->second)[X_ROLE] == 4 && srow != w.site.end() && srow->second.at(1) == owner;
            }
            if (ok) add({5, id});
        }
    }
    return out;
}

// --- 17 (r3): invariants 10, 12 to 16 by an independent scan of the rows -------------------------------------------------------------
// Each problem is one string that starts with `d<invariant>: `. Invariant 11 is the reader's (ST14) and the reference's;
// of invariant 16 the rows show the level indices and the sink bound (the test of a free level needs the plan's wall
// ring, which check-world of the reference makes). `keep` may be null: then the copies and chronicles of 9.2 items 1 and
// 2 are not counted (a hand grid has no world file).
inline std::vector<std::string> hold_invariants_r3(const HoldWorld& h, const Map& t, const HoldKeep* keep) {
    using namespace col;
    using namespace hcol;
    using namespace icol;
    std::vector<std::string> P;
    if (t.at("hold_rich") != 1) return P;
    const World& w = h.w;
    const bool cellars = t.at("hold_cellars") == 1, forms = t.at("hold_forms") == 1, hitems = t.at("hold_items") == 1, wear2 = t.at("hold_wear") == 2;
    const I64 S = t.at("hold_sink_levels") > 0 ? t.at("hold_sink_levels") : t.at("quarter_levels_max");
    const bool chain = chain_on(t);            // (r4) 8.2: the joins are scanned by hold_invariants_r4 (p6_09d_r4_checks.hpp)
    const I64 den_min = den_deep_min(t);       // (r4) 7.4: a den's least depth
    const auto lkind = level_kinds_of(w);
    const auto kind_at = [&lkind](I64 sid, I64 lv) {
        const auto it = lkind.find({sid, lv});
        return it == lkind.end() ? I64{0} : it->second;
    };
    I64 bare_seen = 0, joined_seen = 0, strong_seen = 0;
    for (const auto& [sid, H] : hold_rows(w)) {
        const IRow& s = *H.s;
        const I64 plan = s[S_PLAN];
        const std::string x = "x" + d(sid);
        const auto part_kind = [&h, plan](const IRow& r) { return r[R_PART] > 0 ? h.kind_of(plan, r[R_PART]) : I64{0}; };
        std::vector<I64> quarter;   // the quarter levels, from the top
        for (const IRow& l : w.levels) {
            if (l[0] != sid) continue;
            if (l[LV_LEVEL] < -9 || l[LV_LEVEL] > -1) P.push_back("d16: " + x + " a level outside -9..-1");
            if (l[LV_KIND] == 8) quarter.push_back(l[LV_LEVEL]);
        }
        std::sort(quarter.begin(), quarter.end(), [](I64 a, I64 b) { return a > b; });
        for (std::size_t i = 0; i < quarter.size(); ++i) {
            if (quarter[i] != -2 - static_cast<I64>(i) || quarter[i] < -S) {
                P.push_back("d16: " + x + " quarter level " + d(quarter[i]) + " against the sink bound " + d(S));
                break;
            }
        }
        std::map<I64, const IRow*> hub_of;   // level -> its hub
        for (const IRow* r : H.rm) {
            if ((*r)[R_PART] == 0 && (*r)[R_ROLE] == 5 && (*r)[R_SEQ] != 1 && kind_at(sid, (*r)[R_LEVEL]) == 8) hub_of.emplace((*r)[R_LEVEL], r);
        }
        // 10: a hub on every level that holds a room (bare levels apart); sunk heads hang from the hub; one way down
        if (cellars) {
            for (const I64 lv : quarter) {
                bool any = false;
                for (const IRow* r : H.rm) any = any || (*r)[R_LEVEL] == lv;
                bare_seen += any && !hub_of.count(lv) ? 1 : 0;
            }
            for (const IRow* r : H.rm) {
                const I64 pk = part_kind(*r);
                if (!((*r)[R_PART] > 0 && (*r)[R_LEVEL] < -1 && (pk == 7 || pk == 11))) continue;   // a sunk head: a hall or a gallery
                const auto tli = H.tl.find((*r)[R_SEQ]);
                const IRow* link = tli == H.tl.end() ? nullptr : H.lk[tli->second];
                const auto hub = hub_of.find((*r)[R_LEVEL]);
                if (hub == hub_of.end()) {
                    if (link == nullptr || (*link)[L_A] != 1 || (*link)[L_KIND] < 4 || (*link)[L_KIND] > 6)
                        P.push_back("d10: " + x + " sunk room " + d((*r)[R_SEQ]) + " of a level with no hub does not hang from room 1");
                    continue;
                }
                ++joined_seen;
                if (chain) continue;   // 8.2 (r4): invariants 10 as amended, 17 and 18 are hold_invariants_r4's
                const IRow& Hb = *hub->second;
                std::vector<Pt> pts;
                if (link != nullptr) {
                    const auto dec = decode_points(w.points.at(H.lk_at[tli->second]));
                    if (dec.has_value()) pts = *dec;
                }
                if (link == nullptr || (*link)[L_KIND] != 3 || (*link)[L_A] != Hb[R_SEQ] || (*link)[L_LEVEL] != (*r)[R_LEVEL] || (*link)[L_TO_LEVEL] != (*r)[R_LEVEL] ||
                    pts.size() != 2U) {
                    P.push_back("d10: " + x + " sunk room " + d((*r)[R_SEQ]) + " does not hang from the hub of its level by a passage");
                    continue;
                }
                const Part* p = h.part_of(plan, (*r)[R_PART]);
                if (p == nullptr || p->pts.empty()) continue;
                const Pt Z = pk == 7 ? plot_centroid(p->pts) : p->pts[0];   // 8.1: a hall's middle, a gallery's first point
                if (pts[0] != join_point(Z, {Hb[R_U0], Hb[R_V0], Hb[R_U1], Hb[R_V1]}) || pts[1] != Z)
                    P.push_back("d10: " + x + " the join of room " + d((*r)[R_SEQ]) + " has other points");
            }
            I64 down = 0;
            for (const IRow* l : H.lk) down += (*l)[L_KIND] >= 4 && (*l)[L_KIND] <= 6 && (*l)[L_A] == 1 && hub_of.count((*l)[L_TO_LEVEL]) ? 1 : 0;
            if (down > 1) P.push_back("d10: " + x + " room 1 has " + d(down) + " ways down to hubbed levels");
        }
        // 12: join covers, legs, room sizes
        for (const auto& [lv, hubp] : hub_of) {
            Cover jc;
            for (std::size_t i = 0; i < H.lk.size(); ++i) {
                const IRow& l = *H.lk[i];
                const auto b = H.by.find(l[L_B]);
                if (l[L_KIND] != 3 || l[L_LEVEL] != lv || b == H.by.end() || (*b->second)[R_PART] <= 0) continue;
                const auto dec = decode_points(w.points.at(H.lk_at[i]));
                if (chain) {   // 8.2 (r4): the union of block(q) over the join's lattice points
                    if (dec.has_value() && chain_straight(*dec)) {
                        for (const Pt& q : polyline_walk(*dec)) {
                            for (const Pt& c : chain_block(q)) jc.insert(c);
                        }
                    }
                } else if (dec.has_value() && dec->size() == 2U) {
                    const Cover c = join_cover((*dec)[0], (*dec)[1]);
                    jc.insert(c.begin(), c.end());
                }
            }
            for (const IRow* r : H.rm) {
                if ((*r)[R_LEVEL] != lv || (*r)[R_PART] != 0 || r == hubp) continue;   // T-11: the hub is not tested against the joins
                bool on_join = false;
                if (!jc.empty()) {
                    for (const Pt& c : rect_cover({(*r)[R_U0], (*r)[R_V0], (*r)[R_U1], (*r)[R_V1]})) on_join = on_join || jc.count(c) != 0;
                }
                if (on_join) P.push_back("d12: " + x + " room " + d((*r)[R_SEQ]) + " lies on a join");
                const I64 wd = ((*r)[R_U1] - (*r)[R_U0]) / STEP_M, ht = ((*r)[R_V1] - (*r)[R_V0]) / STEP_M;
                const I64 role = (*r)[R_ROLE], lots = (*r)[R_LOTS];
                if (role == 16 && std::min(wd, ht) != 1) P.push_back("d12: " + x + " leg " + d((*r)[R_SEQ]) + " is not one step wide");
                if (role == 16 && forms && std::max(wd, ht) > t.at("hold_leg_max")) P.push_back("d12: " + x + " leg " + d((*r)[R_SEQ]) + " is " + d(wd) + " by " + d(ht) + " steps");
                // 17 (r4), invariant 12 as amended: the den bound may win over hold_row_deep_max
                const I64 A = (t.at("hold_row_long_max") * 12) / 10, D = std::max((t.at("hold_row_deep_max") * 12) / 10, den_min);
                if (forms && role == 6 && !((wd <= A && ht <= D) || (ht <= A && wd <= D)))
                    P.push_back("d12: " + x + " quarter room " + d((*r)[R_SEQ]) + " is " + d(wd) + " by " + d(ht) + " steps");
                // 19 (r4): in a rough hold (shape 2 or 4) no den is under hold_den_deep_min steps on a side (a den is
                // at least two steps long, so the test is of the lesser side against min(2, the bound); T-27)
                const bool rough = s[S_SHAPE] == 2 || s[S_SHAPE] == 4;
                if (forms && role == 6 && rough && std::min(wd, ht) < std::min<I64>(2, den_min))
                    P.push_back("d19: " + x + " den " + d((*r)[R_SEQ]) + " is " + d(wd) + " by " + d(ht) + " steps, under " + d(den_min));
                if ((role == 6) != (lots >= 1) || ((role == 2 || role == 8) && lots != 0))
                    P.push_back("d12: " + x + " room " + d((*r)[R_SEQ]) + " of role " + d(role) + " holds " + d(lots) + " dwellings");
            }
        }
        // 13, 14: wear. A kept room is room 1 and every room on the way from room 1 to an item (P6-09 invariant 5).
        std::set<I64> kept = {1};
        for (const IRow* it : H.it) {
            I64 at = (*it)[I_ROOM];
            for (int guard = 0; guard < 4096 && at != 0 && !kept.count(at); ++guard) {
                kept.insert(at);
                const IRow* l = H.tree(at);
                at = l == nullptr ? 0 : (*l)[L_A];
            }
        }
        for (const I64 r : kept) {
            if (H.state_of(r) == 2) P.push_back("d14: " + x + " kept room " + d(r) + " is collapsed");
            const IRow* l = H.tree(r);
            if (l != nullptr && (*l)[L_STATE] == 3) P.push_back("d14: " + x + " the tree link of kept room " + d(r) + " is blocked");
        }
        const auto hall = [&part_kind](const IRow& r) { return r[R_SEQ] == 1 || part_kind(r) == 7; };
        bool marked = false, collapsed = false;
        for (const IRow* r : H.rm) {
            marked = marked || (*r)[R_STATE] == 1 || (*r)[R_STATE] == 2;
            collapsed = collapsed || (*r)[R_STATE] == 2;
            if ((*r)[R_STATE] == 2 && hall(*r)) P.push_back("d6: " + x + " hall " + d((*r)[R_SEQ]) + " is collapsed");
        }
        if (wear2 && s[S_DECAY] >= 2) {
            if (!marked) P.push_back("d13: " + x + " (decay " + d(s[S_DECAY]) + ") shows no damaged or collapsed room");
            if (!collapsed && H.blocked_ways() == 0) {
                // the exception: every room but room 1 and the plan halls is kept, and every join and every plan gallery's
                // tunnel leads to a kept room (kept is closed under the way up, so "holds a kept room below" is "is kept")
                I64 loose = 0, way = 0;
                for (const IRow* r : H.rm) {
                    if (!hall(*r) && !kept.count((*r)[R_SEQ]) && loose == 0) loose = (*r)[R_SEQ];
                }
                for (const auto& [b, at] : H.tl) {
                    const IRow& l = *H.lk[at];
                    const auto br = H.by.find(b);
                    const bool gallery_tunnel = l[L_KIND] == 7 && br != H.by.end() && (*br->second)[R_PART] > 0 && (*br->second)[R_ROLE] == 16;
                    if (!kept.count(b) && (l[L_KIND] == 3 || gallery_tunnel) && way == 0) way = b;
                }
                if (loose != 0 || way != 0)
                    P.push_back("d13: " + x + " (decay " + d(s[S_DECAY]) + ") has no break though room " + d(loose) + " or the way to room " + d(way) + " may break");
            }
        }
        // 15: at most one strongroom, on the deepest hubbed level, and then every prize not in a horror's chamber is in it
        std::vector<const IRow*> vaults;
        for (const IRow* r : H.rm) {
            if ((*r)[R_ROLE] == 8 && (*r)[R_PART] == 0 && kind_at(sid, (*r)[R_LEVEL]) == 8) vaults.push_back(r);
        }
        strong_seen += static_cast<I64>(vaults.size());
        const I64 deepest_hub = hub_of.empty() ? 0 : hub_of.begin()->first;   // the map ascends: the first key is the deepest level
        if (vaults.size() > 1U || (!vaults.empty() && (!hitems || hub_of.empty() || (*vaults[0])[R_LEVEL] != deepest_hub))) {
            P.push_back("d15: " + x + " strongrooms: " + d(static_cast<I64>(vaults.size())));
        } else if (!vaults.empty()) {
            for (const IRow* it : H.it) {
                const auto room = H.by.find((*it)[I_ROOM]);
                const I64 role = room == H.by.end() ? 0 : (*room->second)[R_ROLE];
                if ((*it)[I_KIND] == 3 && (*it)[I_ROOM] != (*vaults[0])[R_SEQ] && role != 7)
                    P.push_back("d15: " + x + " prize item " + d((*it)[I_SEQ]) + " lies outside the strongroom");
            }
        }
        std::vector<Pt> have;
        std::set<Pt> named;
        for (const IRow* it : H.it) {
            const Pt e = {(*it)[I_KIND], (*it)[I_REF]};
            have.push_back(e);
            if ((e.first == 4 || e.first == 5) && !named.insert(e).second) P.push_back("d15: " + x + " names a copy or chronicle twice");
        }
        if (hitems && keep != nullptr) {
            const auto want = hold_items_expected(w, *keep, H);
            for (const Pt& e : want) {
                const auto n = std::count(have.begin(), have.end(), e);
                if (n != 1) P.push_back("d15: " + x + " holds the item " + d(e.first) + "/" + d(e.second) + " " + d(static_cast<I64>(n)) + " times");
            }
            std::set<Pt> own;   // what the hold's member sites bring by P6-09 12 (roles 1 and 2)
            for (const IRow& r : w.sites) {
                if (r[X_STRUCTURE] != sid || (r[X_ROLE] != 1 && r[X_ROLE] != 2)) continue;
                const auto b = keep->books.find(r[X_SITE]);
                if (b != keep->books.end()) {
                    for (const I64 id : b->second) own.insert({4, id});
                }
                const auto c = keep->chron.find(r[X_SITE]);
                if (c != keep->chron.end()) {
                    for (const I64 id : c->second) own.insert({5, id});
                }
            }
            for (const Pt& e : have) {
                if ((e.first == 4 || e.first == 5) && !own.count(e) && std::find(want.begin(), want.end(), e) == want.end())
                    P.push_back("d15: " + x + " item " + d(e.first) + "/" + d(e.second) + " names no row of 9.2");
            }
        }
    }
    if (cellars && bare_seen > w.meta_int("structures.hold_bare"))
        P.push_back("d10: " + d(bare_seen) + " levels hold rooms and no hub against hold_bare " + d(w.meta_int("structures.hold_bare")));
    if (joined_seen != w.meta_int("structures.hold_joined"))
        P.push_back("d10: " + d(joined_seen) + " sunk heads hang from a hub against hold_joined " + d(w.meta_int("structures.hold_joined")));
    if (strong_seen != w.meta_int("structures.hold_strongrooms"))
        P.push_back("d15: " + d(strong_seen) + " strongrooms against hold_strongrooms " + d(w.meta_int("structures.hold_strongrooms")));
    return P;
}

// --- 18.1: what RH12 to RH17 count for a hold, from the rows -------------------------------------------------------------------------
inline I64 span_of(const std::vector<Rect>& rects) {   // RH12: the sum of the two sides of the box around the rooms
    if (rects.empty()) return 0;
    I64 u0 = rects[0][0], v0 = rects[0][1], u1 = rects[0][2], v1 = rects[0][3];
    for (const Rect& r : rects) {
        u0 = std::min(u0, r[0]);
        v0 = std::min(v0, r[1]);
        u1 = std::max(u1, r[2]);
        v1 = std::max(v1, r[3]);
    }
    return (u1 - u0) + (v1 - v0);
}
struct Level3 {
    I64 level = 0, span = 0, legs = 0, quarters = 0, lots = 0, turn = 0;
    friend bool operator==(const Level3&, const Level3&) = default;
};
struct Hold3 {
    I64 settlement = 0, span1 = 0, row_area = 0, thin = 0, marked = 0, broken = 0, plan_collapsed = 0, items = 0, strongroom = 0;
    std::string kinds;                 // the item kinds, ascending, joined by `/`; `-` none
    std::map<I64, Level3> levels;      // every used level below -1 that holds a room (the golden lists the population levels)
};
inline std::map<I64, Hold3> hold3_facts(const HoldWorld& h) {
    using namespace col;
    using namespace hcol;
    const World& w = h.w;
    const auto lkind = level_kinds_of(w);
    std::map<I64, Hold3> out;
    for (const auto& [sid, H] : hold_rows(w)) {
        Hold3 m;
        m.settlement = (*H.s)[S_OWNER];
        const I64 plan = (*H.s)[S_PLAN];
        std::vector<Rect> first;
        std::map<I64, std::vector<Rect>> rects;
        std::map<I64, I64> per;
        std::vector<I64> row_areas;
        bool collapsed = false;
        for (const IRow* rp : H.rm) {
            const IRow& r = *rp;
            const auto lk = lkind.find({sid, r[R_LEVEL]});
            const I64 k = lk == lkind.end() ? 0 : lk->second;
            const Rect rc = {r[R_U0], r[R_V0], r[R_U1], r[R_V1]};
            if (r[R_LEVEL] == -1) first.push_back(rc);
            m.marked = m.marked || r[R_STATE] == 1 || r[R_STATE] == 2 ? 1 : 0;
            collapsed = collapsed || r[R_STATE] == 2;
            m.plan_collapsed += r[R_PART] > 0 && r[R_STATE] == 2 ? 1 : 0;
            m.strongroom = m.strongroom || (r[R_ROLE] == 8 && r[R_PART] == 0 && k == 8) ? 1 : 0;
            if (r[R_PART] > 0 && h.kind_of(plan, r[R_PART]) == 12) row_areas.push_back((rc[2] - rc[0]) * (rc[3] - rc[1]));
            if (k != 7 && k != 8) continue;
            ++per[r[R_LEVEL]];
            if (r[R_LEVEL] == -1) continue;
            rects[r[R_LEVEL]].push_back(rc);
            Level3& L = m.levels[r[R_LEVEL]];
            L.level = r[R_LEVEL];
            if (r[R_PART] != 0) continue;
            L.legs += r[R_ROLE] == 16 ? 1 : 0;
            L.quarters += r[R_ROLE] == 6 ? 1 : 0;
            L.lots += r[R_LOTS];
            L.turn = L.turn || is_leg_off_leg(H, r) ? 1 : 0;
        }
        for (auto& [lv, L] : m.levels) L.span = span_of(rects[lv]);
        for (const auto& [lv, n] : per) m.thin += lv < -1 && n < 3 ? 1 : 0;
        m.span1 = span_of(first);
        m.row_area = lower_median(row_areas);
        m.broken = (collapsed || H.blocked_ways() > 0) ? 1 : 0;
        m.items = static_cast<I64>(H.it.size());
        std::set<I64> kinds;
        for (const IRow* it : H.it) kinds.insert((*it)[icol::I_KIND]);
        for (const I64 k : kinds) m.kinds += (m.kinds.empty() ? "" : "/") + d(k);
        if (m.kinds.empty()) m.kinds = "-";
        out[sid] = std::move(m);
    }
    return out;
}
// RH14: two levels of a hold are alike when their hub middles lie within 8 m of each other on both plan axes, they have
// as many added legs, and the legs, paired in descending order of length, have the same long axis and lengths within
// 25% of the longer of each pair. A level with no hub is alike to none.
inline bool levels_alike(const HoldRows& H, I64 level_a, I64 level_b) {
    using namespace col;
    struct Shape {
        bool hub = false;
        Pt mid;
        std::vector<Pt> legs;   // (length in metres, 0 = long on u, 1 = long on v), descending
    };
    const auto shape_of = [&H](I64 lv) {
        Shape sh;
        for (const IRow* rp : H.rm) {
            const IRow& r = *rp;
            if (r[R_LEVEL] != lv || r[R_PART] != 0) continue;
            const I64 du = r[R_U1] - r[R_U0], dv = r[R_V1] - r[R_V0];
            if (r[R_ROLE] == 5 && !sh.hub) {
                sh.hub = true;
                sh.mid = {fdiv(r[R_U0] + r[R_U1], 2), fdiv(r[R_V0] + r[R_V1], 2)};
            }
            if (r[R_ROLE] == 16) sh.legs.push_back({std::max(du, dv), du >= dv ? 0 : 1});
        }
        std::sort(sh.legs.begin(), sh.legs.end(), [](const Pt& a, const Pt& b) { return a > b; });
        return sh;
    };
    const Shape a = shape_of(level_a), b = shape_of(level_b);
    if (!a.hub || !b.hub || iabs(a.mid.first - b.mid.first) > 8 || iabs(a.mid.second - b.mid.second) > 8 || a.legs.size() != b.legs.size()) return false;
    for (std::size_t i = 0; i < a.legs.size(); ++i) {
        if (a.legs[i].second != b.legs[i].second || 4 * iabs(a.legs[i].first - b.legs[i].first) > std::max(a.legs[i].first, b.legs[i].first)) return false;
    }
    return true;
}

// The golden's `case <name> hold3 x<id> ...` lines: structure id -> word -> value. The word `levels` is `-` or a list of
// `level:span:legs:quarters:lots:turn` joined by commas, one for each population level.
inline std::map<I64, std::map<std::string, std::string>> golden_hold3(const std::string& name) {
    std::map<I64, std::map<std::string, std::string>> out;
    for (const std::string& l : hcase_lines(name, "hold3")) {
        const auto w = words(l);
        REQUIRE(w.size() >= 3U);
        REQUIRE(w.size() % 2 == 1U);
        std::map<std::string, std::string> f;
        for (std::size_t i = 1; i + 1 < w.size(); i += 2) f[w[i]] = w[i + 1];
        out[std::stoll(w[0].substr(1))] = std::move(f);
    }
    return out;
}
inline std::vector<Level3> golden_levels3(const std::string& text) {
    std::vector<Level3> out;
    if (text == "-") return out;
    std::string cur;
    const auto push = [&out, &cur]() {
        std::vector<I64> v;
        std::string n;
        for (const char c : cur + ":") {
            if (c == ':') {
                v.push_back(std::stoll(n));
                n.clear();
            } else {
                n += c;
            }
        }
        REQUIRE(v.size() == 6U);
        out.push_back(Level3{v[0], v[1], v[2], v[3], v[4], v[5]});
        cur.clear();
    };
    for (const char c : text) {
        if (c == ',') {
            push();
        } else {
            cur += c;
        }
    }
    push();
    return out;
}
// A world's holds against the golden's hold3 lines of a case; the problems, each one string.
inline std::vector<std::string> hold3_problems(const HoldWorld& h, const std::string& name) {
    std::vector<std::string> P;
    const auto want = golden_hold3(name);
    const auto have = hold3_facts(h);
    if (want.size() != have.size()) P.push_back(d(static_cast<I64>(have.size())) + " holds against " + d(static_cast<I64>(want.size())));
    for (const auto& [id, f] : want) {
        const auto it = have.find(id);
        if (it == have.end()) {
            P.push_back("x" + d(id) + " is no hold");
            continue;
        }
        const Hold3& m = it->second;
        const std::vector<std::pair<std::string, I64>> ints = {{"settlement", m.settlement}, {"span1", m.span1}, {"row_area", m.row_area}, {"thin", m.thin},
                                                               {"marked", m.marked}, {"broken", m.broken}, {"plan_collapsed", m.plan_collapsed},
                                                               {"items", m.items}, {"strongroom", m.strongroom}};
        for (const auto& [k, v] : ints) {
            if (f.at(k) != d(v)) P.push_back("x" + d(id) + " " + k + ": the golden has " + f.at(k) + ", the rows " + d(v));
        }
        if (f.at("kinds") != m.kinds) P.push_back("x" + d(id) + " kinds: the golden has " + f.at("kinds") + ", the rows " + m.kinds);
        for (const Level3& L : golden_levels3(f.at("levels"))) {
            const auto lv = m.levels.find(L.level);
            if (lv == m.levels.end() || !(lv->second == L)) P.push_back("x" + d(id) + " level " + d(L.level) + " differs from the golden's");
        }
    }
    return P;
}

}  // namespace p609d_f
