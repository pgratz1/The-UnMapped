#pragma once

// P6-09d richer holds (docs/specs/p6-09d-richer-holds.md r1): the test writer's checks, written from the spec and ported
// from the reference (worldgen/tests/reference/p6_09_structures_reference.py, the block "P6-09d"). Nothing here names
// the stage's API: the covers of spec 2 (a rectangle, a plot polygon, a gallery band, in doubled coordinates), the small
// rules of 6 and 7 (the great hall's order, the levels and room counts by population, the hub's half side and search
// order), the golden's `vector` lines, the readers of worldgen/tests/golden/p6-09d-holds.txt and of the hand grids
// worldgen/tests/data/holds/grids.txt, and the invariants of spec 17 with the report lines of spec 15 by an independent
// scan of a world's rows. Readings of the spec are numbered T-n in the section "P6-09d" of
// docs/reviews/p6-09-tests-notes.md.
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

#include "p6_09_checks.hpp"

namespace p609d_f {

using namespace p609_f;

inline constexpr I64 HOLD_LOT_STEPS = 4;   // 7.5: a dwelling for every four square steps of an added quarter room
using Cover = std::set<Pt>;                // cells (x, y) of 1 m in plan metres

// --- 2: covers --------------------------------------------------------------------------------------------------------------
// The cells of a stored rectangle [u0, u1) x [v0, v1).
inline Cover rect_cover(const Rect& rc) {
    Cover out;
    for (I64 y = rc[1]; y < rc[3]; ++y) {
        for (I64 x = rc[0]; x < rc[2]; ++x) out.insert({x, y});
    }
    return out;
}
// The cells whose centre (2x + 1, 2y + 1) is strictly inside the polygon: inside by the even-odd rule over its edges in
// doubled coordinates, and on no edge. A centre is odd and a vertex even, so no centre lies level with a vertex.
inline Cover poly_cover(const std::vector<Pt>& pts) {
    Cover out;
    if (pts.empty()) return out;
    I64 x0 = pts[0].first, x1 = pts[0].first, y0 = pts[0].second, y1 = pts[0].second;
    for (const Pt& p : pts) {
        x0 = std::min(x0, p.first);
        x1 = std::max(x1, p.first);
        y0 = std::min(y0, p.second);
        y1 = std::max(y1, p.second);
    }
    const std::size_t n = pts.size();
    for (I64 y = y0; y < y1; ++y) {
        const I64 cy = 2 * y + 1;
        for (I64 x = x0; x < x1; ++x) {
            const I64 cx = 2 * x + 1;
            bool inside = false, on = false;
            for (std::size_t i = 0; i < n && !on; ++i) {
                const I64 ax = 2 * pts[i].first, ay = 2 * pts[i].second;
                const I64 bx = 2 * pts[(i + 1) % n].first, by = 2 * pts[(i + 1) % n].second;
                const I64 cr = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
                if (cr == 0 && std::min(ax, bx) <= cx && cx <= std::max(ax, bx) && std::min(ay, by) <= cy && cy <= std::max(ay, by)) {
                    on = true;
                } else if ((ay > cy) != (by > cy) && (cr > 0) == (by > ay)) {
                    inside = !inside;
                }
            }
            if (inside && !on) out.insert({x, y});
        }
    }
    return out;
}
// The cells whose centre is nearer than wd (doubled units) to the segment A'B' in doubled coordinates: a band wd metres
// wide with round ends. Integers only: the distance is compared squared.
inline Cover gallery_cover(Pt a, Pt b, I64 wd) {
    Cover out;
    const I64 ax = 2 * a.first, ay = 2 * a.second, bx = 2 * b.first, by = 2 * b.second;
    const I64 dx = bx - ax, dy = by - ay, dd = dx * dx + dy * dy;
    const I64 m = wd / 2 + 1;
    for (I64 y = std::min(a.second, b.second) - m; y <= std::max(a.second, b.second) + m; ++y) {
        const I64 cy = 2 * y + 1;
        for (I64 x = std::min(a.first, b.first) - m; x <= std::max(a.first, b.first) + m; ++x) {
            const I64 cx = 2 * x + 1;
            const I64 ex = cx - ax, ey = cy - ay;
            const I64 s = ex * dx + ey * dy;
            bool ok = false;
            if (s <= 0) {
                ok = ex * ex + ey * ey < wd * wd;
            } else if (s >= dd) {
                ok = (cx - bx) * (cx - bx) + (cy - by) * (cy - by) < wd * wd;
            } else {
                const I64 c = dx * ey - dy * ex;
                ok = c * c < wd * wd * dd;
            }
            if (ok) out.insert({x, y});
        }
    }
    return out;
}
inline std::string cells_text(const Cover& cs) {   // by (y, x), `x,y` joined by spaces; `-` when empty
    std::vector<Pt> v(cs.begin(), cs.end());
    std::sort(v.begin(), v.end(), [](const Pt& p, const Pt& q) { return std::pair<I64, I64>{p.second, p.first} < std::pair<I64, I64>{q.second, q.first}; });
    std::string out;
    for (const Pt& p : v) out += (out.empty() ? "" : " ") + d(p.first) + "," + d(p.second);
    return out.empty() ? "-" : out;
}

// --- 5 to 7: the small rules ----------------------------------------------------------------------------------------------------
inline int hall_class(I64 use) { return use == 10 ? 0 : ((use == 11 || use == 27 || use == 30 || use == 31) ? 1 : 2); }   // 5 step 1
// 7.1: Q_P, the levels by population before the floor hold.
inline I64 hold_levels_pop(const Map& t, I64 pop) {
    return std::min<I64>(t.at("quarter_levels_max"), 1 + (pop >= t.at("quarter_pop_2") ? 1 : 0) + (pop >= t.at("quarter_pop_3") ? 1 : 0));
}
// 7.2: (n_r, n_g) of an added level.
inline std::pair<I64, I64> hold_room_counts(const Map& t, I64 pop) {
    const I64 nr = std::min<I64>(t.at("hold_rooms_max"), t.at("hold_rooms_min") + pop / t.at("hold_room_people"));
    return {nr, nr == 0 ? 0 : std::min<I64>(4, std::max<I64>(2, (nr + 2) / 3))};
}
inline I64 hub_half(I64 a, I64 permille) { return std::max<I64>(1, (a * permille) / 2000); }   // 7.3 step 1, in steps
// 7.3 step 1: the offsets (i, j) tried for the hub's centre, in the order (max(|i|, |j|), j, i).
inline std::vector<Pt> hub_candidates(I64 search) {
    std::vector<std::array<I64, 3>> keys;
    for (I64 i = -search; i <= search; ++i) {
        for (I64 j = -search; j <= search; ++j) keys.push_back({std::max(iabs(i), iabs(j)), j, i});
    }
    std::sort(keys.begin(), keys.end());
    std::vector<Pt> out;
    for (const auto& k : keys) out.push_back({k[2], k[1]});
    return out;
}
// 6: the great hall among the halls: the larger area, then the as-built name (reading T-8), then the smaller seq.
struct Hall {
    I64 area = 0;
    int named = 0;
    I64 seq = 0;
};
inline std::size_t great_hall_order(const std::vector<Hall>& halls) {
    std::size_t best = 0;
    const auto key = [](const Hall& h) { return std::array<I64, 3>{-h.area, h.named ? 0 : 1, h.seq}; };
    for (std::size_t i = 1; i < halls.size(); ++i) {
        if (key(halls[i]) < key(halls[best])) best = i;
    }
    return best;
}
inline I64 added_lots(I64 wf, I64 wr) { return std::max<I64>(1, (wf * wr) / HOLD_LOT_STEPS); }   // 7.5

// The golden's `vector` lines other than the keyed draws, in the reference's order.
inline std::vector<std::string> vectors() {
    std::vector<std::string> out;
    struct Case {
        std::string name, kind;
        std::vector<I64> flat;
    };
    const std::vector<Case> covers = {
        {"rect", "rect", {-2, 3, 1, 5}},
        {"square_plot", "poly", {0, 0, 4, 0, 4, 4, 0, 4}},
        {"rotated_plot_edge_centres", "poly", {0, 3, 3, 0, 6, 3, 3, 6}},
        {"triangle_edge_centres", "poly", {0, 0, 5, 0, 0, 5}},
        {"sliver_empty", "poly", {0, 0, 9, 0, 9, 0, 0, 0}},
        {"line_empty", "poly", {0, 0, 7, 3}},
        {"gallery_axis_w2", "gallery", {0, 0, 6, 0, 2}},
        {"gallery_axis_w3", "gallery", {0, 0, 6, 0, 3}},
        {"gallery_axis_y_w3", "gallery", {2, -1, 2, 4, 3}},
        {"gallery_45_w2", "gallery", {0, 0, 5, 5, 2}},
        {"gallery_45_w3", "gallery", {0, 0, 5, 5, 3}},
        {"gallery_exact_wd", "gallery", {0, 0, 0, 8, 5}},
        {"gallery_zero_length_w3", "gallery", {4, 4, 4, 4, 3}},
        {"gallery_zero_length_w1", "gallery", {4, 4, 4, 4, 1}},
        {"gallery_w0_empty", "gallery", {0, 0, 6, 0, 0}},
        {"gallery_skew_w4", "gallery", {-3, 1, 4, 3, 4}},
    };
    for (const Case& c : covers) {
        Cover cs;
        if (c.kind == "rect") {
            cs = rect_cover({c.flat[0], c.flat[1], c.flat[2], c.flat[3]});
        } else if (c.kind == "poly") {
            std::vector<Pt> pts;
            for (std::size_t i = 0; i + 1 < c.flat.size(); i += 2) pts.push_back({c.flat[i], c.flat[i + 1]});
            cs = poly_cover(pts);
        } else {
            cs = gallery_cover({c.flat[0], c.flat[1]}, {c.flat[2], c.flat[3]}, c.flat[4]);
        }
        std::string flat;
        for (const I64 v : c.flat) flat += (flat.empty() ? "" : " ") + d(v);
        out.push_back("cover " + c.name + " " + c.kind + " " + flat + " : " + d(static_cast<I64>(cs.size())) + " " + cells_text(cs));
    }
    Map t = absent_060();
    t["quarter_levels_max"] = 3;
    t["quarter_pop_2"] = 1000;
    t["quarter_pop_3"] = 3000;
    for (const I64 pop : {I64{0}, I64{999}, I64{1000}, I64{2999}, I64{3000}, I64{4959}, I64{6000}, I64{1000000}}) {
        const auto c = hold_room_counts(t, pop);
        out.push_back("hold_rooms pop " + d(pop) + " people 1000 min 4 max 10 : " + d(c.first) + " " + d(c.second) + " levels " + d(hold_levels_pop(t, pop)));
    }
    const std::vector<std::array<I64, 3>> sets = {{0, 0, 1000}, {0, 16, 1}, {16, 16, 1000}, {1, 1, 1000}, {0, 3, 500}, {2, 12, 250}};
    for (const auto& s : sets) {
        Map tt = t;
        tt["hold_rooms_min"] = s[0];
        tt["hold_rooms_max"] = s[1];
        tt["hold_room_people"] = s[2];
        for (const I64 pop : {I64{0}, I64{999}, I64{1000}, I64{6000}, I64{1000000}}) {
            const auto c = hold_room_counts(tt, pop);
            out.push_back("hold_rooms pop " + d(pop) + " people " + d(s[2]) + " min " + d(s[0]) + " max " + d(s[1]) + " : " + d(c.first) + " " + d(c.second));
        }
    }
    for (const I64 lm : {I64{1}, I64{2}, I64{3}}) {
        Map tt = t;
        tt["quarter_levels_max"] = lm;
        for (const I64 pop : {I64{0}, I64{999}, I64{1000}, I64{2999}, I64{3000}})
            out.push_back("hold_levels pop " + d(pop) + " levels_max " + d(lm) + " : " + d(hold_levels_pop(tt, pop)));
    }
    for (const I64 a : {I64{2}, I64{10}, I64{14}, I64{32}}) {
        for (const I64 pm : {I64{250}, I64{600}, I64{1000}}) out.push_back("hub_half a " + d(a) + " permille " + d(pm) + " : " + d(hub_half(a, pm)));
    }
    for (const I64 search : {I64{0}, I64{1}, I64{2}}) {
        std::string text;
        for (const Pt& p : hub_candidates(search)) text += (text.empty() ? "" : " ") + d(p.first) + "," + d(p.second);
        out.push_back("hub_candidates search " + d(search) + " : " + text);
    }
    const std::vector<std::pair<std::string, std::vector<Hall>>> greats = {
        {"largest_wins", {{100, 1, 1}, {400, 0, 2}, {144, 0, 3}}},
        {"equal_named_first", {{196, 0, 1}, {196, 1, 3}, {196, 0, 2}}},
        {"equal_unnamed_seq", {{196, 0, 4}, {196, 0, 2}, {100, 1, 1}}},
        {"room1_named_tie", {{784, 1, 1}, {784, 0, 2}}},
        {"room1_unnamed_tie", {{784, 0, 1}, {784, 1, 5}, {784, 1, 3}}},
        {"alone", {{16, 1, 1}}},
    };
    for (const auto& [name, halls] : greats) {
        std::string text;
        for (const Hall& h : halls) text += (text.empty() ? "" : " ") + d(h.area) + ":" + d(h.named) + ":" + d(h.seq);
        out.push_back("great_hall " + name + " halls " + text + " : " + d(static_cast<I64>(great_hall_order(halls))));
    }
    for (const I64 use : {I64{10}, I64{11}, I64{27}, I64{30}, I64{31}, I64{12}, I64{20}, I64{28}}) out.push_back("hall_class use " + d(use) + " : " + d(hall_class(use)));
    const std::vector<Pt> steps = {{1, 1}, {2, 2}, {2, 3}, {3, 3}, {4, 5}, {5, 5}, {1, 3}};
    for (const Pt& s : steps) out.push_back("lots steps " + d(s.first) + " " + d(s.second) + " : " + d(added_lots(s.first, s.second)));
    return out;
}

// --- the golden files and the hand grids -------------------------------------------------------------------------------------------
inline const std::vector<std::string>& holds_golden_lines() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-09d-holds.txt"));
    return g;
}
inline std::vector<std::string> hgolden_with(const std::string& prefix) {
    std::vector<std::string> out;
    for (const std::string& l : holds_golden_lines()) {
        if (l.rfind(prefix, 0) == 0) out.push_back(l);
    }
    return out;
}
inline std::vector<std::string> hgolden_after(const std::string& prefix) {
    std::vector<std::string> out;
    for (const std::string& l : hgolden_with(prefix)) out.push_back(l.substr(prefix.size()));
    return out;
}
inline std::vector<std::string> hcase_lines(const std::string& name, const std::string& kind) {
    return hgolden_after("case " + name + " " + kind + " ");
}
inline const std::vector<std::string>& holds_identity_lines() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-09d-identity.txt"));
    return g;
}
inline std::string holds_grids_path() { return source_path("worldgen/tests/data/holds/grids.txt"); }
inline std::vector<Grid> holds_grids() {
    std::vector<Grid> out;
    for (const std::string& l : file_lines(holds_grids_path())) {
        const auto w = words(l);
        if (w.empty()) continue;
        if (w[0] == "grid") {
            out.push_back(Grid{w.at(1), {}});
        } else if (w[0] != "end") {
            REQUIRE(!out.empty());
            out.back().lines.push_back(w);
        }
    }
    return out;
}
// The golden's rows of one table of a hand grid of grids.txt (data/holds), each as its integer cells (a blob reads 0).
inline std::vector<IRow> grid_rows(const std::string& grid, const std::string& table_name) {
    std::vector<IRow> out;
    for (const std::string& l : hgolden_after("grid " + grid + " row " + table_name + " ")) {
        IRow cells;
        std::string cur;
        const auto push = [&cells, &cur]() {
            bool number = !cur.empty();
            for (std::size_t i = 0; i < cur.size(); ++i) number = number && ((cur[i] >= '0' && cur[i] <= '9') || (i == 0 && cur[i] == '-' && cur.size() > 1));
            // the last cell of a room or link row is a hex blob: it may look like a number, and is never read as one
            cells.push_back(number && cur.size() < 18 ? std::stoll(cur) : 0);
            cur.clear();
        };
        for (const char c : l) {
            if (c == '|') {
                push();
            } else {
                cur += c;
            }
        }
        push();
        out.push_back(cells);
    }
    return out;
}
// The blob (last cell) of each row of a table of a hand grid, as bytes.
inline std::vector<std::string> grid_blobs(const std::string& grid, const std::string& table_name) {
    std::vector<std::string> out;
    for (const std::string& l : hgolden_after("grid " + grid + " row " + table_name + " ")) {
        const std::string h = l.substr(l.rfind('|') + 1);
        std::string bytes;
        for (std::size_t i = 0; i + 1 < h.size(); i += 2) bytes.push_back(static_cast<char>(std::stoi(h.substr(i, 2), nullptr, 16)));
        out.push_back(bytes);
    }
    return out;
}
inline I64 grid_meta(const std::string& grid, const std::string& counter) {
    const auto l = hgolden_after("grid " + grid + " meta structures." + counter + " ");
    REQUIRE(l.size() == 1U);
    return std::stoll(l[0]);
}

// --- a world's holds: the rows and the plan parts --------------------------------------------------------------------------------
struct Part {
    I64 kind = 0, use = 0, width = 0, ref = 0;
    std::vector<Pt> pts;
};
struct HoldWorld {
    World w;
    std::map<std::pair<I64, I64>, Part> part;   // (plan, seq) -> part
    const Part* part_of(I64 plan, I64 seq) const {
        const auto it = part.find({plan, seq});
        return it == part.end() ? nullptr : &it->second;
    }
    I64 kind_of(I64 plan, I64 seq) const {
        const Part* p = part_of(plan, seq);
        return p == nullptr ? 0 : p->kind;
    }
};
inline HoldWorld load_hold_world(const std::string& path) {
    HoldWorld h;
    h.w = load_world(path);
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    // plan_part (plan, seq, kind, use, race, width, ref, points): the blob is 17.1's codec (the reference reads it so)
    for (const Cells& c : table(opened.value(), "plan_part")) {
        Part p;
        p.kind = c.at(2).integer;
        p.use = c.at(3).integer;
        p.width = c.at(5).integer;
        p.ref = c.at(6).integer;
        const auto pts = decode_points(c.at(7).bytes);
        if (pts.has_value()) p.pts = *pts;
        h.part[{c.at(0).integer, c.at(1).integer}] = std::move(p);
    }
    return h;
}
namespace hcol {
inline constexpr std::size_t R_SITE = 9, R_LOTS = 11, L_PART = 11, S_DESCENT = 23, LV_LEVEL = 1, LV_KIND = 2;
}
// The cover of a room of a hold (2): its part's polygon or band for a plan room, else its rectangle.
inline Cover room_cover(const HoldWorld& h, I64 plan, const IRow& r) {
    using namespace col;
    const Part* p = r[R_PART] > 0 ? h.part_of(plan, r[R_PART]) : nullptr;
    if (p == nullptr) return rect_cover({r[R_U0], r[R_V0], r[R_U1], r[R_V1]});
    if (p->kind == 11) return p->pts.size() == 2 ? gallery_cover(p->pts[0], p->pts[1], p->width) : Cover{};
    return poly_cover(p->pts);
}
// 13 ST6: the group of a plan room: a gallery (its own seq), and the lot rows joined to it by a kind-7 link.
inline std::map<I64, I64> room_groups(const HoldWorld& h, I64 plan, const std::vector<const IRow*>& rm, const std::vector<const IRow*>& lk) {
    using namespace col;
    std::map<I64, I64> grp;
    for (const IRow* r : rm) {
        if ((*r)[R_PART] > 0 && h.kind_of(plan, (*r)[R_PART]) == 11) grp[(*r)[R_SEQ]] = (*r)[R_SEQ];
    }
    for (const IRow* l : lk) {
        const I64 a = (*l)[L_A], b = (*l)[L_B];
        const auto g = grp.find(a);
        if ((*l)[L_KIND] == 7 && a != b && g != grp.end() && g->second == a) grp.emplace(b, a);
    }
    return grp;
}
// The pairs (a, b), a < b in row order, of rooms of one level of a hold whose covers share a cell, a gallery and its own
// rows apart (2, 13 ST6).
inline std::vector<Pt> hold_overlaps(const HoldWorld& h, I64 plan, const std::vector<const IRow*>& rm, const std::vector<const IRow*>& lk) {
    using namespace col;
    const auto grp = room_groups(h, plan, rm, lk);
    std::vector<Cover> cov;
    for (const IRow* r : rm) cov.push_back(room_cover(h, plan, *r));
    std::vector<Pt> out;
    for (std::size_t i = 0; i < rm.size(); ++i) {
        for (std::size_t j = i + 1; j < rm.size(); ++j) {
            const IRow& x = *rm[i];
            const IRow& y = *rm[j];
            if (x[R_LEVEL] != y[R_LEVEL]) continue;
            const auto gx = grp.find(x[R_SEQ]), gy = grp.find(y[R_SEQ]);
            if (gx != grp.end() && gy != grp.end() && gx->second == gy->second) continue;
            bool shared = false;
            const Cover& fewer = cov[i].size() <= cov[j].size() ? cov[i] : cov[j];
            const Cover& more = cov[i].size() <= cov[j].size() ? cov[j] : cov[i];
            for (const Pt& c : fewer) {
                if (more.count(c)) {
                    shared = true;
                    break;
                }
            }
            if (shared) out.push_back({x[R_SEQ], y[R_SEQ]});
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

// The invariants of spec 17 that the rows show (2 to 7; 1, 8 and 9 are the P6-09 scan, the identity golden and the reader):
// each problem is one string that starts with `d<invariant>: `.
inline std::vector<std::string> hold_invariants(const HoldWorld& h, const Map& t) {
    using namespace col;
    using namespace hcol;
    std::vector<std::string> P;
    const World& w = h.w;
    const bool rich = t.at("hold_rich") == 1;
    std::map<std::pair<I64, I64>, I64> lkind;
    for (const IRow& l : w.levels) lkind[{l[0], l[LV_LEVEL]}] = l[LV_KIND];
    for (const IRow& s : w.st) {
        if (s[S_TYPE] != 13) continue;
        const I64 sid = s[S_ID], plan = s[S_PLAN];
        const std::string x = "x" + d(sid);
        std::vector<const IRow*> rm, lk, planned;
        for (const IRow& r : w.rooms) {
            if (r[0] == sid) rm.push_back(&r);
        }
        for (const IRow& l : w.links) {
            if (l[0] == sid) lk.push_back(&l);
        }
        std::map<I64, const IRow*> byseq;
        std::set<I64> parts_used;
        for (const IRow* r : rm) {
            byseq[(*r)[R_SEQ]] = r;
            if ((*r)[R_PART] > 0) {
                planned.push_back(r);
                if (!parts_used.insert((*r)[R_PART]).second) P.push_back("d7: " + x + " a plan part gives two rooms");
            }
        }
        // 6: a plan room is never collapsed; with hold_wear 0, or decay below 2, it is intact. (r3) With hold_wear 2 a
        // plan room of role 6 or 16 of a hold of decay 2 or more may be collapsed.
        const bool wear2 = rich && t.at("hold_wear") == 2;
        for (const IRow* r : planned) {
            const bool may = wear2 && ((*r)[R_ROLE] == 6 || (*r)[R_ROLE] == 16) && s[S_DECAY] >= 2;
            if ((*r)[R_STATE] == 2 && !may) P.push_back("d6: " + x + " plan room " + d((*r)[R_SEQ]) + " is collapsed");
            if ((*r)[R_STATE] != 0 && (t.at("hold_wear") == 0 || s[S_DECAY] < 2)) P.push_back("d6: " + x + " plan room " + d((*r)[R_SEQ]) + " is not intact");
        }
        if (!rich) continue;
        // 2: no two rooms of a level share a cell
        for (const Pt& p : hold_overlaps(h, plan, rm, lk)) P.push_back("d2: " + x + " rooms " + d(p.first) + " and " + d(p.second) + " overlap");
        // 3: one great hall, a hall (room 1 or a plot's room), and no hall has a larger rectangle
        const auto area = [](const IRow& r) { return (r[R_U1] - r[R_U0]) * (r[R_V1] - r[R_V0]); };
        std::vector<const IRow*> great, halls;
        for (const IRow* r : rm) {
            if ((*r)[R_ROLE] == 3) great.push_back(r);
            if ((*r)[R_SEQ] == 1 || ((*r)[R_PART] > 0 && h.kind_of(plan, (*r)[R_PART]) == 7)) halls.push_back(r);
        }
        bool great_ok = great.size() == 1U && std::find(halls.begin(), halls.end(), great[0]) != halls.end();
        if (great_ok) {
            for (const IRow* hall : halls) great_ok = great_ok && area(*hall) <= area(*great[0]);
        }
        if (!great_ok) P.push_back("d3: " + x + " great hall");
        // 4: a lot row is a room only with its gallery's room; the dwellings of the plan rooms are the rows' lot counts
        std::set<I64> gallery_parts;
        for (const IRow* r : planned) {
            if (h.kind_of(plan, (*r)[R_PART]) == 11) gallery_parts.insert((*r)[R_PART]);
        }
        I64 lots = 0;
        for (const IRow* r : planned) {
            lots += (*r)[R_LOTS];
            const Part* p = h.part_of(plan, (*r)[R_PART]);
            if (p == nullptr || p->kind != 12) continue;
            if (!gallery_parts.count(p->ref)) P.push_back("d4: " + x + " lot row " + d((*r)[R_SEQ]) + " without its gallery's room");
            if ((*r)[R_LOTS] != p->use) P.push_back("d4: " + x + " lot row " + d((*r)[R_SEQ]) + " holds " + d((*r)[R_LOTS]) + " dwellings against " + d(p->use));
        }
        I64 want = 0;
        for (const auto& [key, p] : h.part) {
            if (key.first == plan && p.kind == 12 && gallery_parts.count(p.ref)) want += p.use;
        }
        if (lots != want) P.push_back("d4: " + x + " dwellings of plan rooms " + d(lots) + " against " + d(want));
        // 5: an added quarter level with a room has one hub, at most four galleries off it and at most hold_rooms_max
        // quarter rooms, each off a gallery or the hub, and one way down into the hub
        std::set<I64> lvs;
        for (const IRow* r : rm) lvs.insert((*r)[R_LEVEL]);
        for (const I64 lv : lvs) {
            const auto lk_it = lkind.find({sid, lv});
            if (lk_it == lkind.end() || lk_it->second != 8) continue;
            // (r3) 5 amended: at most 12 legs and one strongroom (role 8); a chamber (role 2) is a cellar level's
            // quarter room, at most hold_cellar_rooms of them and never beside a quarter room of role 6
            std::vector<const IRow*> add, hubs, gals, qs, chambers, vaults;
            for (const IRow* r : rm) {
                if ((*r)[R_LEVEL] != lv || (*r)[R_PART] != 0) continue;
                add.push_back(r);
                if ((*r)[R_ROLE] == 5) hubs.push_back(r);
                if ((*r)[R_ROLE] == 16) gals.push_back(r);
                if ((*r)[R_ROLE] == 6) qs.push_back(r);
                if ((*r)[R_ROLE] == 2) chambers.push_back(r);
                if ((*r)[R_ROLE] == 8) vaults.push_back(r);
            }
            if (add.empty()) continue;
            if (hubs.size() != 1U || gals.size() > 12U || static_cast<I64>(qs.size()) > t.at("hold_rooms_max") || vaults.size() > 1U ||
                static_cast<I64>(chambers.size()) > t.at("hold_cellar_rooms") || (!qs.empty() && !chambers.empty()) ||
                add.size() != 1U + gals.size() + qs.size() + chambers.size() + vaults.size()) {
                P.push_back("d5: " + x + " level " + d(lv) + ": " + d(static_cast<I64>(hubs.size())) + " hubs, " + d(static_cast<I64>(gals.size())) + " galleries, " +
                            d(static_cast<I64>(qs.size())) + " quarter rooms");
                continue;
            }
            const IRow& hub = *hubs[0];
            const auto r1 = byseq.find(1);
            if (r1 != byseq.end()) {
                const I64 side = (*r1->second)[R_U1] - (*r1->second)[R_U0];   // 7.3: the hub's side is at most room 1's
                if (hub[R_U1] - hub[R_U0] > side || hub[R_V1] - hub[R_V0] > side) P.push_back("d3: " + x + " hub " + d(hub[R_SEQ]) + " is larger than room 1");
            }
            std::vector<const IRow*> opened = gals;
            opened.insert(opened.end(), qs.begin(), qs.end());
            opened.insert(opened.end(), chambers.begin(), chambers.end());
            opened.insert(opened.end(), vaults.begin(), vaults.end());
            for (const IRow* r : opened) {
                const IRow* src = nullptr;
                for (const IRow* l : lk) {
                    if ((*l)[L_KIND] == 2 && (*l)[L_B] == (*r)[R_SEQ] && (*l)[L_LEVEL] == lv && (*l)[L_TO_LEVEL] == lv) {
                        const auto it = byseq.find((*l)[L_A]);
                        src = it == byseq.end() ? nullptr : it->second;
                        break;
                    }
                }
                // (r3) a leg opens off the hub or off an earlier leg (7.4: arms that turn, cross galleries, spurs)
                const bool ok = src != nullptr && (*src)[R_LEVEL] == lv && (*src)[R_PART] == 0 && (*src)[R_SEQ] < (*r)[R_SEQ] &&
                                ((*src)[R_ROLE] == 5 || (*src)[R_ROLE] == 16);
                if (!ok) P.push_back("d5: " + x + " room " + d((*r)[R_SEQ]) + " opens off no gallery or hub");
                if ((*r)[R_ROLE] == 6 && (*r)[R_LOTS] < 1) P.push_back("d4: " + x + " added quarter room " + d((*r)[R_SEQ]) + " has no dwelling");
            }
            std::vector<const IRow*> down;
            for (const IRow* l : lk) {
                if ((*l)[L_KIND] >= 4 && (*l)[L_KIND] <= 6 && (*l)[L_B] == hub[R_SEQ]) down.push_back(l);
            }
            bool way = down.size() == 1U;
            if (way) {
                const auto from = byseq.find((*down[0])[L_A]);
                way = from != byseq.end() && (*from->second)[R_LEVEL] > lv;
                // 8: a shaft (kind 5) when the levels are not neighbours or the hold's descent is a shaft, else a stair
                if (way) way = ((*down[0])[L_KIND] == 5) == ((*from->second)[R_LEVEL] - lv != 1 || s[S_DESCENT] == 2);
            }
            if (!way) P.push_back("d5: " + x + " hub " + d(hub[R_SEQ]) + " has a bad way down");
        }
    }
    return P;
}

// --- 15: the five report lines, from the rows -------------------------------------------------------------------------------------
inline I64 lower_median(std::vector<I64> v) {
    if (v.empty()) return 0;
    std::sort(v.begin(), v.end());
    return v[(v.size() - 1) / 2];
}
inline std::string joined(const std::vector<I64>& v) {
    std::string out;
    for (const I64 x : v) out += (out.empty() ? "" : "/") + d(x);
    return out;
}
// hold_rooms, hold_levels, hold_fit, hold_rooms_p50, hold_wear (reading T-9: an added room is a room of part 0 other than
// room 1 on a level of kind 7 or 8; a hold's room count leaves out rooms of role 15).
inline std::vector<std::string> hold_report_lines(const HoldWorld& h) {
    using namespace col;
    using namespace hcol;
    const World& w = h.w;
    std::map<I64, I64> plan_of;   // hold -> plan
    for (const IRow& s : w.st) {
        if (s[S_TYPE] == 13) plan_of[s[S_ID]] = s[S_PLAN];
    }
    std::map<std::pair<I64, I64>, I64> lkind, per;
    for (const IRow& l : w.levels) lkind[{l[0], l[LV_LEVEL]}] = l[LV_KIND];
    I64 plan = 0, rows = 0, hubs = 0, gals = 0, qs = 0, damaged = 0, fallen = 0;
    std::map<I64, I64> count;
    for (const auto& [id, p] : plan_of) count[id] = 0;
    for (const IRow& r : w.rooms) {
        const auto ho = plan_of.find(r[0]);
        if (ho == plan_of.end()) continue;
        ++per[{r[0], r[R_LEVEL]}];
        count[r[0]] += r[R_ROLE] != 15 ? 1 : 0;
        const I64 k = lkind[{r[0], r[R_LEVEL]}];
        if (r[R_PART] > 0) {
            ++plan;
            rows += h.kind_of(ho->second, r[R_PART]) == 12 ? 1 : 0;
            damaged += r[R_STATE] == 1 ? 1 : 0;
        } else if (r[R_SEQ] != 1 && (k == 7 || k == 8)) {
            hubs += r[R_ROLE] == 5 ? 1 : 0;
            gals += r[R_ROLE] == 16 ? 1 : 0;
            qs += r[R_ROLE] == 6 ? 1 : 0;
            fallen += r[R_STATE] == 2 ? 1 : 0;
        }
    }
    I64 used = 0, five = 0;
    for (const IRow& l : w.levels) {
        if (!plan_of.count(l[0]) || (l[LV_KIND] != 7 && l[LV_KIND] != 8)) continue;
        ++used;
        const auto it = per.find({l[0], l[LV_LEVEL]});
        five += it != per.end() && it->second >= 5 ? 1 : 0;
    }
    std::vector<I64> rc;
    for (const auto& [id, n] : count) rc.push_back(n);
    std::sort(rc.begin(), rc.end());
    return {"hold_rooms = " + joined({plan, rows, hubs, gals, qs}),
            "hold_levels = " + joined({used, five, w.meta_int("structures.hold_bare")}),
            "hold_fit = " + joined({w.meta_int("structures.hold_sunk"), w.meta_int("structures.hold_unroomed"), w.meta_int("structures.hold_floored")}),
            "hold_rooms_p50 = " + joined({lower_median(rc), rc.empty() ? 0 : rc.front(), rc.empty() ? 0 : rc.back()}),
            "hold_wear = " + joined({damaged, fallen})};
}

// The golden's `case <name> hold x<id> ...` words of every hold, from the rows (without `settlement`, `pop` and `decay`,
// which the caller reads from the golden line): levels, rooms, per_level, plan, rows, hubs, galleries, quarters, lots,
// great, damaged, collapsed.
inline std::map<I64, std::map<std::string, std::string>> hold_facts(const HoldWorld& h) {
    using namespace col;
    using namespace hcol;
    const World& w = h.w;
    std::map<I64, std::map<std::string, std::string>> out;
    for (const IRow& s : w.st) {
        if (s[S_OWNER_TYPE] != 4) continue;
        const I64 sid = s[S_ID], plan = s[S_PLAN];
        std::vector<I64> used;   // the hall and quarter levels, from the top
        for (const IRow& l : w.levels) {
            if (l[0] == sid && (l[LV_KIND] == 7 || l[LV_KIND] == 8)) used.push_back(l[LV_LEVEL]);
        }
        std::sort(used.begin(), used.end(), [](I64 a, I64 b) { return a > b; });
        std::map<I64, I64> per;
        I64 rooms = 0, planned = 0, rows = 0, hubs = 0, gals = 0, qs = 0, lots = 0, great = 0, damaged = 0, fallen = 0;
        for (const IRow& r : w.rooms) {
            if (r[0] != sid) continue;
            ++rooms;
            ++per[r[R_LEVEL]];
            lots += r[R_LOTS];
            if (r[R_ROLE] == 3 && great == 0) great = r[R_SEQ];
            damaged += r[R_STATE] == 1 ? 1 : 0;
            fallen += r[R_STATE] == 2 ? 1 : 0;
            const bool on_used = std::find(used.begin(), used.end(), r[R_LEVEL]) != used.end();
            if (r[R_PART] > 0) {
                ++planned;
                rows += h.kind_of(plan, r[R_PART]) == 12 ? 1 : 0;
            } else if (r[R_SEQ] != 1 && on_used) {
                hubs += r[R_ROLE] == 5 ? 1 : 0;
                gals += r[R_ROLE] == 16 ? 1 : 0;
                qs += r[R_ROLE] == 6 ? 1 : 0;
            }
        }
        std::vector<I64> pl;
        for (const I64 lv : used) pl.push_back(per[lv]);
        out[sid] = {{"settlement", d(s[S_OWNER])}, {"decay", d(s[S_DECAY])}, {"levels", d(static_cast<I64>(used.size()))}, {"rooms", d(rooms)},
                    {"per_level", joined(pl)}, {"plan", d(planned)}, {"rows", d(rows)}, {"hubs", d(hubs)}, {"galleries", d(gals)},
                    {"quarters", d(qs)}, {"lots", d(lots)}, {"great", d(great)}, {"damaged", d(damaged)}, {"collapsed", d(fallen)}};
    }
    return out;
}
// The golden's hold lines of a case: `x<id>` -> word -> value.
inline std::map<I64, std::map<std::string, std::string>> golden_hold_facts(const std::string& name) {
    std::map<I64, std::map<std::string, std::string>> out;
    for (const std::string& l : hcase_lines(name, "hold")) {
        const auto w = words(l);
        REQUIRE(w.size() >= 3U);
        REQUIRE(w.size() % 2 == 1U);
        std::map<std::string, std::string> f;
        for (std::size_t i = 1; i + 1 < w.size(); i += 2) f[w[i]] = w[i + 1];
        out[std::stoll(w[0].substr(1))] = std::move(f);
    }
    return out;
}

}  // namespace p609d_f
