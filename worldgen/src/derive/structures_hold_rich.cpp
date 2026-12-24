// P6-09d richer holds (docs/specs/p6-09d-richer-holds.md): the covers of
// section 2 and the rules H1 to H5. The plan's halls, galleries and lot rows
// become rooms (H1), each group on the first level where it overlaps nothing
// (H2); the largest hall is the great hall (H3); every quarter level of the
// population gets a hub, galleries and quarter rooms the plan does not hold
// (H4), joined hub to hub (H5). Integers only; every order ends in a seq or
// an index.

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "structures_internal.hpp"

namespace worldgen::derive {

// --- 2: covers -------------------------------------------------------------------------------------------

StructureCover structure_cover_rect(std::int64_t u0, std::int64_t v0, std::int64_t u1, std::int64_t v1) {
    StructureCover c;
    if (u0 < u1 && v0 < v1) {
        c.x0 = u0;
        c.y0 = v0;
        c.x1 = u1;
        c.y1 = v1;
        c.full = true;
    }
    return c;
}

namespace {

// A cover over the box [x0, x1) x [y0, y1) from a test of each cell's doubled
// centre; the box shrinks to nothing when no cell is covered.
template <class Inside>
StructureCover cover_of_box(std::int64_t x0, std::int64_t y0, std::int64_t x1, std::int64_t y1,
                            const Inside& inside) {
    StructureCover c;
    if (x0 >= x1 || y0 >= y1) {
        return c;
    }
    c.x0 = x0;
    c.y0 = y0;
    c.x1 = x1;
    c.y1 = y1;
    c.cells.assign(static_cast<std::size_t>((x1 - x0) * (y1 - y0)), std::uint8_t{0});
    bool any = false;
    std::size_t at = 0;
    for (std::int64_t y = y0; y < y1; ++y) {
        for (std::int64_t x = x0; x < x1; ++x, ++at) {
            if (inside(PlanVec{2 * x + 1, 2 * y + 1})) {
                c.cells[at] = std::uint8_t{1};
                any = true;
            }
        }
    }
    if (!any) {
        c = StructureCover{};
    }
    return c;
}

}  // namespace

StructureCover structure_cover_polygon(std::span<const PlanVec> points) {
    if (points.size() < 3U) {
        return StructureCover{};
    }
    std::int64_t x0 = points[0].x, y0 = points[0].y, x1 = points[0].x, y1 = points[0].y;
    for (const PlanVec& p : points) {
        x0 = std::min(x0, p.x);
        y0 = std::min(y0, p.y);
        x1 = std::max(x1, p.x);
        y1 = std::max(y1, p.y);
    }
    const auto inside = [&points](PlanVec c) {
        bool in = false;
        for (std::size_t i = 0; i < points.size(); ++i) {
            const PlanVec a{2 * points[i].x, 2 * points[i].y};
            const PlanVec q = points[(i + 1U) % points.size()];
            const PlanVec b{2 * q.x, 2 * q.y};
            const std::int64_t cross = plan_cross(b - a, c - a);
            if (cross == 0 && c.x >= std::min(a.x, b.x) && c.x <= std::max(a.x, b.x) &&
                c.y >= std::min(a.y, b.y) && c.y <= std::max(a.y, b.y)) {
                return false;  // on an edge: not covered
            }
            // the crossing rule: the edge spans the centre's row (a vertex is
            // even, a centre odd, so never level with one) and lies to its right
            if ((a.y > c.y) != (b.y > c.y) && ((b.y > a.y) == (cross > 0))) {
                in = !in;
            }
        }
        return in;
    };
    return cover_of_box(x0, y0, x1, y1, inside);
}

StructureCover structure_cover_gallery(PlanVec a, PlanVec b, std::int64_t wd) {
    if (wd <= 0) {
        return StructureCover{};
    }
    const PlanVec a2{2 * a.x, 2 * a.y}, b2{2 * b.x, 2 * b.y};
    const PlanVec d = b2 - a2;
    const std::int64_t d2 = plan_len2(d), w2 = wd * wd;
    const auto inside = [&](PlanVec c) {
        const PlanVec e = c - a2;
        const std::int64_t s = e.x * d.x + e.y * d.y;
        if (s <= 0) {
            return plan_len2(e) < w2;
        }
        if (s >= d2) {
            return plan_len2(c - b2) < w2;
        }
        const std::int64_t cross = plan_cross(d, e);
        return cross * cross < w2 * d2;
    };
    // a centre nearer than wd doubled units lies within wd / 2 metres
    const std::int64_t m = plan_div(wd, 2) + 1;
    return cover_of_box(std::min(a.x, b.x) - m, std::min(a.y, b.y) - m, std::max(a.x, b.x) + m,
                        std::max(a.y, b.y) + m, inside);
}

bool structure_covers_overlap(const StructureCover& a, const StructureCover& b) noexcept {
    const std::int64_t x0 = std::max(a.x0, b.x0), y0 = std::max(a.y0, b.y0);
    const std::int64_t x1 = std::min(a.x1, b.x1), y1 = std::min(a.y1, b.y1);
    if (x0 >= x1 || y0 >= y1) {
        return false;
    }
    if (a.full && b.full) {
        return true;
    }
    for (std::int64_t y = y0; y < y1; ++y) {
        for (std::int64_t x = x0; x < x1; ++x) {
            if (a.at(x, y) && b.at(x, y)) {
                return true;
            }
        }
    }
    return false;
}

namespace structures_detail {

StructureCover part_cover(const Part& q) {
    if (q.kind == PART_PLOT || q.kind == PART_LOT_ROW) {
        return structure_cover_polygon(q.pts);
    }
    if (q.kind != PART_TUNNEL || q.pts.empty()) {
        return StructureCover{};
    }
    if (q.pts.size() <= 2U) {
        return structure_cover_gallery(q.pts.front(), q.pts.back(), q.width);
    }
    // a line of more than two points: the union of its segments' bands
    std::vector<StructureCover> bands;
    std::int64_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    for (std::size_t i = 1; i < q.pts.size(); ++i) {
        StructureCover band = structure_cover_gallery(q.pts[i - 1U], q.pts[i], q.width);
        if (band.x0 >= band.x1) {
            continue;
        }
        if (bands.empty()) {
            x0 = band.x0;
            y0 = band.y0;
            x1 = band.x1;
            y1 = band.y1;
        } else {
            x0 = std::min(x0, band.x0);
            y0 = std::min(y0, band.y0);
            x1 = std::max(x1, band.x1);
            y1 = std::max(y1, band.y1);
        }
        bands.push_back(std::move(band));
    }
    StructureCover c;
    if (bands.empty()) {
        return c;
    }
    c.x0 = x0;
    c.y0 = y0;
    c.x1 = x1;
    c.y1 = y1;
    c.cells.assign(static_cast<std::size_t>((x1 - x0) * (y1 - y0)), std::uint8_t{0});
    for (const StructureCover& band : bands) {
        for (std::int64_t y = band.y0; y < band.y1; ++y) {
            for (std::int64_t x = band.x0; x < band.x1; ++x) {
                if (band.at(x, y)) {
                    c.cells[static_cast<std::size_t>((y - y0) * (x1 - x0) + (x - x0))] = std::uint8_t{1};
                }
            }
        }
    }
    return c;
}

namespace {

// A group of H2: a plot hall alone, or a gallery with its lot rows.
struct Group {
    int cls = 0;                     // 0 the below square, 1 a seat, 2 another hall, 3 a gallery
    const Part* head = nullptr;
    std::vector<const Part*> rows;   // seq order
    std::vector<StructureCover> covers;  // the head's, then the rows'
    int level = 0;                   // -1 ... -L; 0 unroomed
    int room = 0;                    // the head's room
};

bool seat_use(int use) noexcept {
    return use == 11 || use == 27 || use == 30 || use == 31;
}

}  // namespace

void Maker::make_hold_rich() {
    const PlanInfo& plan = *p_.plan;
    const StructuresTuning& t = w_.in.tuning;
    top_ = -1;
    base_ = 0;
    const PlanVec c = plan.c;
    const std::int64_t levels_max = t.quarter_levels_max;  // L
    const std::int64_t a = hold_gate_half(plan, k_.hall_m);
    const auto descent_kind = [this](int upper, int lower) {
        return upper - lower != 1 ? LINK_SHAFT
                                  : (k_.descent == 1 ? LINK_STAIR : (k_.descent == 2 ? LINK_SHAFT : LINK_RAMP));
    };

    // H1: the groups. Halls: the below plots a hall tunnel serves (L-3, L-4).
    std::vector<Group> halls, galleries;
    for (const Part& q : plan.parts) {
        if (q.kind == PART_PLOT && q.below) {
            bool has_tunnel = false;
            for (const Part& tunnel : plan.parts) {
                has_tunnel =
                    has_tunnel || (tunnel.kind == PART_TUNNEL && tunnel.use == TUNNEL_HALL && tunnel.ref == q.seq);
            }
            if (!has_tunnel) {
                continue;
            }
            Group g;
            g.cls = q.use == 10 ? 0 : (seat_use(q.use) ? 1 : 2);
            g.head = &q;
            halls.push_back(std::move(g));
        } else if (q.kind == PART_TUNNEL && q.use == TUNNEL_GALLERY) {
            Group g;
            g.cls = 3;
            g.head = &q;
            for (const Part& row : plan.parts) {
                if (row.kind == PART_LOT_ROW && row.ref == q.seq) {
                    g.rows.push_back(&row);
                }
            }
            galleries.push_back(std::move(g));
        }
    }
    // H2: a level for every group, halls by (class, seq), then galleries by seq
    std::vector<std::vector<StructureCover>> placed(static_cast<std::size_t>(levels_max) + 1U);  // by k
    placed[1].push_back(structure_cover_rect(c.x - a, c.y - a, c.x + a, c.y + a));
    std::vector<Group*> order;
    for (int cls = 0; cls <= 2; ++cls) {
        for (Group& g : halls) {
            if (g.cls == cls) {
                order.push_back(&g);
            }
        }
    }
    for (Group& g : galleries) {
        order.push_back(&g);
    }
    std::int64_t deepest = 1;
    for (Group* g : order) {
        g->covers.push_back(part_cover(*g->head));
        for (const Part* row : g->rows) {
            g->covers.push_back(part_cover(*row));
        }
        for (std::int64_t k = 1; k <= levels_max && g->level == 0; ++k) {
            const std::vector<StructureCover>& there = placed[static_cast<std::size_t>(k)];
            bool free = true;
            for (std::size_t i = 0; i < g->covers.size() && free; ++i) {
                for (std::size_t j = 0; j < there.size() && free; ++j) {
                    free = !structure_covers_overlap(g->covers[i], there[j]);
                }
            }
            if (free) {
                g->level = static_cast<int>(-k);
            }
        }
        if (g->level == 0) {
            w_.counters.hold_unroomed += static_cast<std::int64_t>(g->covers.size());
            continue;
        }
        std::vector<StructureCover>& there = placed[static_cast<std::size_t>(-g->level)];
        for (StructureCover& cover : g->covers) {
            there.push_back(std::move(cover));
        }
        g->covers.clear();
        if (g->level < -1) {
            ++w_.counters.hold_sunk;
            deepest = std::max<std::int64_t>(deepest, -g->level);
        }
    }
    // 7.1: the levels
    std::int64_t q_people = structure_hold_levels(t, plan.population);  // Q_P
    if (t.hold_floor == 1 && w_.floor_hold == p_.owner) {
        q_people = std::max(q_people, std::min<std::int64_t>(2, levels_max));
    }
    const std::int64_t q_levels = std::max(q_people, deepest);  // Q
    const bool rough = rough_family(FAMILY_HOLD);
    add_level(-1, 0, LEVEL_HALL, FAMILY_HOLD, 0, false);
    for (std::int64_t k = 2; k <= q_levels; ++k) {
        add_level(static_cast<int>(-k), 0, LEVEL_QUARTER, FAMILY_HOLD, 0, rough);  // 7.3 step 5: added rooms only
    }
    const auto boxed_room = [this](int level, const std::array<std::int64_t, 4>& box, int role, int part,
                                   int parent) {
        Level& l = *level_at(level);
        const bool was_rough = l.rough;
        l.rough = false;  // a plan room never has an outline (L-12)
        const int seq = add_room(l, 4000 + l.next_i++, Rect{}, role, false, parent);
        l.rough = was_rough;
        Room& r = room(seq);
        r.boxed = true;
        r.box = box;
        r.part = part;
        return seq;
    };
    // room 1 and the entrance (10.1)
    boxed_room(-1, {c.x - a, c.y - a, c.x + a, c.y + a}, ROOM_ENTRY, 0, 0);
    {
        Link& link = add_link(LINK_ENTRANCE, LINK_OPEN, 0, -1, 0, 1, {0, 0, 0, 0});
        link.tree = 1;
        link.pts.push_back(c);
    }
    // the plot halls in seq order (10.2), on their levels
    int named = 0;  // the hall 10.1 and 10.2 would name the great hall
    for (Group& g : halls) {
        if (g.level == 0) {
            continue;
        }
        const Part& q = *g.head;
        g.room = boxed_room(g.level, hold_box(q.pts, c), seat_use(q.use) ? ROOM_SEAT_HALL : ROOM_CIVIC_HALL, q.seq, 1);
        if (q.use == 10 && named == 0) {
            named = g.room;
        }
        if (seat_use(q.use) && seat_hall_ == 0) {
            seat_hall_ = g.room;  // 10.7 as amended: the first seat hall, whatever its role
        }
    }
    if (named == 0) {
        named = 1;
    }
    // H5: the links of the halls, in tunnel seq order
    {
        std::vector<int> served;
        for (const Part& q : plan.parts) {
            if (q.kind != PART_TUNNEL || (q.use != TUNNEL_HALL && q.use != TUNNEL_LOOP)) {
                continue;
            }
            const Group* g = nullptr;
            for (const Group& h : halls) {
                if (h.head->seq == q.ref && h.room != 0) {
                    g = &h;
                }
            }
            if (g == nullptr) {
                continue;
            }
            const int b = g->room;
            const bool loop = q.use == TUNNEL_LOOP;
            if (loop || g->level == -1) {
                Link& link = add_link(LINK_TUNNEL, LINK_OPEN, g->level, g->level, loop ? b : 1, b, {1, 0, 0, q.seq});
                link.part = q.seq;
                link.width = static_cast<int>(q.width);
                if (!loop && std::find(served.begin(), served.end(), b) == served.end()) {
                    link.tree = b;
                    served.push_back(b);
                }
                continue;
            }
            // a hall that sank: its tunnel is a way down from the gate hall
            Link& link = add_link(descent_kind(-1, g->level), LINK_OPEN, -1, g->level, 1, b, {1, 0, 0, q.seq});
            link.part = q.seq;
            link.pts.push_back(part_centroid(*g->head));
            if (std::find(served.begin(), served.end(), b) == served.end()) {
                link.tree = b;
                served.push_back(b);
            }
        }
    }
    // the galleries in seq order, each followed by its rows
    for (std::size_t n = 0; n < galleries.size(); ++n) {
        Group& g = galleries[n];
        if (g.level == 0) {
            continue;
        }
        const Part& q = *g.head;
        const auto gi = static_cast<std::int64_t>(n);
        g.room = boxed_room(g.level, hold_box(q.pts, c), ROOM_GALLERY, q.seq, 1);
        if (g.level == -1) {
            Link& link = add_link(LINK_TUNNEL, LINK_OPEN, -1, -1, 1, g.room, {1, 0, 1, gi});
            link.part = q.seq;
            link.width = static_cast<int>(q.width);
            link.tree = g.room;
        } else {
            Link& link = add_link(descent_kind(-1, g.level), LINK_OPEN, -1, g.level, 1, g.room, {1, 0, 1, gi});
            link.tree = g.room;
            link.pts.push_back(q.pts.empty() ? c : q.pts.front());
        }
        for (const Part* row : g.rows) {
            const int seq = boxed_room(g.level, hold_box(row->pts, c), ROOM_QUARTER, row->seq, g.room);
            room(seq).lots = row->use;
            Link& link = add_link(LINK_TUNNEL, LINK_OPEN, g.level, g.level, g.room, seq, {1, 0, 1, gi});
            link.part = row->seq;
            link.width = static_cast<int>(row->width);
            link.tree = seq;
        }
    }
    // H3: the great hall is the largest hall (area; the named hall; smaller seq)
    {
        const auto area = [this](int seq) {
            const std::array<std::int64_t, 4>& b = room(seq).box;
            return (b[2] - b[0]) * (b[3] - b[1]);
        };
        int best = 1;
        for (const Group& g : halls) {
            if (g.room == 0) {
                continue;
            }
            const std::int64_t x = area(g.room), y = area(best);
            if (x > y || (x == y && g.room == named && best != named)) {
                best = g.room;
            }
        }
        room(best).role = ROOM_GREAT_HALL;
        great_hall_ = best;
    }
    // H4: the added levels -2 ... -Q_P, downward
    const std::int64_t n_r = structure_hold_rooms(t, plan.population);
    const std::int64_t n_g = structure_hold_galleries(n_r);
    const std::int64_t hs = structure_hold_hub_steps(a, t.hold_hub_permille);
    int upper_hub = 0;
    for (std::int64_t k = 2; k <= q_people; ++k) {
        Level& l = *level_at(static_cast<int>(-k));
        const std::vector<StructureCover>& plan_rooms = placed[static_cast<std::size_t>(k)];
        const auto fits_here = [&](const Rect& r) {
            // 7.3: (a) and (b) among the added rooms of the level. A plan room
            // has no local rectangle (Rect{} at the origin, which would read
            // as overlapping any candidate that straddles it); its cover is
            // tested below.
            for (const int s : l.rooms) {
                if (!room(s).boxed && overlap(r, room(s).r)) {
                    return false;
                }
            }
            const std::array<std::int64_t, 4> box = structure_room_rect(en_, facing_, r);
            const StructureCover cover = structure_cover_rect(box[0], box[1], box[2], box[3]);
            for (const StructureCover& other : plan_rooms) {
                if (structure_covers_overlap(cover, other)) {
                    return false;
                }
            }
            return true;
        };
        // 1. the hub, under the gate hall: rings outward in (ring, j, i) order
        std::optional<Rect> hub_rect;
        for (std::int64_t ring = 0; ring <= t.hold_hub_search && !hub_rect; ++ring) {
            for (std::int64_t j = -ring; j <= ring && !hub_rect; ++j) {
                for (std::int64_t i = -ring; i <= ring && !hub_rect; ++i) {
                    if (std::max(i < 0 ? -i : i, j < 0 ? -j : j) != ring) {
                        continue;
                    }
                    const Rect r{i - hs, j - hs, i + hs, j + hs};
                    if (fits_here(r)) {
                        hub_rect = r;
                    }
                }
            }
        }
        if (!hub_rect) {
            ++w_.counters.hold_bare;
            continue;
        }
        const int from = upper_hub != 0 ? upper_hub : 1;
        const int hub = add_room(l, 0, *hub_rect, ROOM_CIVIC_HALL, false, from);
        l.entry = hub;
        {
            const int from_level = room(from).level;
            Link& link =
                add_link(descent_kind(from_level, l.index), LINK_OPEN, from_level, l.index, from, hub, {1, l.order, -1, 0});
            link.tree = hub;
            link.pts.push_back(plan_of(hub_rect->f0 + hub_rect->f1, hub_rect->r0 + hub_rect->r1));
        }
        upper_hub = hub;
        // 2. the galleries, on the hub's sides
        std::vector<std::pair<int, int>> laid;  // (room, hub side), placement order
        const std::int64_t turn = pick_i(ds(4096 * lambda(l.index) + 4092, 0), 4);
        const std::int64_t span_n = std::max<std::int64_t>(1, k_.k.span_max - k_.k.span_min + 1);
        for (std::int64_t j = 0; j < n_g; ++j) {
            const int idx = static_cast<int>(1 + j);
            const int sigma = static_cast<int>((j + turn) % 4);
            const std::int64_t first = k_.sc(k_.k.span_min + pick_i(ds(key(l, idx), 0), span_n));
            bool done = false;
            for (const std::int64_t len : {first, first / 2, first / 4}) {
                if (done || len < 2) {
                    continue;
                }
                const bool along_f = sigma == 0 || sigma == 2;
                const std::int64_t wf = along_f ? len : 1, wr = along_f ? 1 : len;
                const Rect hr = room(hub).r;
                const std::int64_t slide = along_f ? plan_div(hr.wr() - wr, 2) : plan_div(hr.wf() - wf, 2);
                const Try tr = attach(hr, wf, wr, sigma, 0, slide);
                if (!fits_here(tr.c)) {
                    continue;
                }
                const int seq = add_room(l, idx, tr.c, ROOM_GALLERY, false, hub);
                join(l, hub, seq, tr, LINK_OPEN, false);
                laid.emplace_back(seq, sigma);
                done = true;
            }
            if (!done) {
                ++w_.counters.rooms_dropped;
            }
        }
        // 3. the quarter rooms, off the galleries' long sides (off the hub when none was laid)
        for (std::int64_t m = 0; m < n_r; ++m) {
            const int idx = static_cast<int>(n_g + 1 + m);
            const auto [wf, wr] = size_of(l, idx, false);
            const std::int64_t b = key(l, idx);
            bool done = false;
            for (std::int64_t at = 0; at < t.attempts && !done; ++at) {
                int parent = hub;
                int sigma = 0;
                if (laid.empty()) {
                    sigma = static_cast<int>(pick_i(dg(b, 8 * at + 2), 4));
                } else {
                    const std::pair<int, int>& g = laid[static_cast<std::size_t>(
                        pick_i(dg(b, 8 * at + 1), static_cast<std::int64_t>(laid.size())))];
                    parent = g.first;
                    sigma = static_cast<int>((g.second == 0 || g.second == 2 ? 1 : 0) + 2 * pick_i(dg(b, 8 * at + 2), 2));
                }
                const Rect pr = room(parent).r;
                const auto [lo, hi] = slide_range(pr, wf, wr, sigma);
                const Try tr = attach(pr, wf, wr, sigma, 0, lo + pick_i(dg(b, 8 * at + 4), hi - lo + 1));
                if (!fits_here(tr.c)) {
                    continue;
                }
                const int seq = add_room(l, idx, tr.c, ROOM_QUARTER, false, parent);
                room(seq).lots = static_cast<int>(std::max<std::int64_t>(1, (wf * wr) / HOLD_LOT_STEPS));
                join(l, parent, seq, tr, LINK_OPEN, false);
                done = true;
            }
            if (!done) {
                ++w_.counters.rooms_dropped;
            }
        }
        // 4. loops among the added rooms (plan rooms are boxed and take none)
        loops(l);
    }
    delve(q_levels, upper_hub);
}

// 10.5 as amended by P6-09d H5: the delving levels below the quarter levels,
// the first reached at C from the deepest placed hub, else from room 1.
void Maker::delve(std::int64_t q_levels, int from_hub) {
    const PlanVec c = p_.plan->c;
    const std::int64_t depth = w_.warren_depth(p_.owner);
    const std::int64_t seal = depth > 0 ? w_.warren_seal(p_.owner) : 0;
    std::optional<PlanVec> from = PlanVec{0, 0};
    int from_room = from_hub != 0 ? from_hub : 1;
    std::size_t upper = 0;
    for (std::int64_t k = 1; k <= depth; ++k) {
        const int index = static_cast<int>(-std::max<std::int64_t>(q_levels, 1) - k);
        const std::size_t at = levels_.size();
        Level& l = add_level(index, 0, LEVEL_DELVING, FAMILY_HOLD, w_.warren_event(p_.owner, k),
                             rough_family(FAMILY_HOLD));
        std::vector<Spec> specs;
        if (k == depth && seal != 0) {
            Spec gate;
            gate.role = ROOM_GATE;
            gate.owner = 0;
            gate.unit = true;
            gate.far_role = ROOM_INHABITANT;
            gate.far_main = true;
            gate.door = LINK_SEALED;
            specs.push_back(gate);
        }
        mine_level(l, from, count_of(l), specs);
        loops(levels_[at]);
        if (k == 1) {
            const Level& low = levels_[at];
            const int from_level = room(from_room).level;
            const int kind = from_level - low.index != 1
                                 ? LINK_SHAFT
                                 : (k_.descent == 1 ? LINK_STAIR : (k_.descent == 2 ? LINK_SHAFT : LINK_RAMP));
            Link& link = add_link(kind, LINK_OPEN, from_level, low.index, from_room, low.entry, {1, low.order, -1, 0});
            link.tree = low.entry;
            link.pts.push_back(c);
            room(low.entry).parent = from_room;
        } else {
            descend(levels_[upper], from_room, *from, levels_[at]);
        }
        const std::pair<int, PlanVec> d = descent_of(levels_[at]);
        from_room = d.first;
        from = d.second;
        upper = at;
    }
}

}  // namespace structures_detail

}  // namespace worldgen::derive
