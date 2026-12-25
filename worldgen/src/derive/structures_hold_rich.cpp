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
    std::vector<int> row_rooms;      // the rows' rooms, seq order
    int join_a = 0;                  // r4 8.2: the near room of its join
    std::vector<PlanVec> join_pts;   // r4 8.2: the stored points of its join
};

// r4 8.2: a candidate join of head o by its end e to the connected head at
// position pos of P, with corner choice c. The walk runs from z to `corner`
// (jc unit steps) and on to n (d steps in all); a straight route has
// corner = n.
struct JoinCand {
    std::int64_t d = 0;
    int o = 0, e = 0, pos = 0, c = 0;
    PlanVec n, z, corner;
    std::int64_t jc = 0;
    bool bent = false;
};

std::int64_t abs_i(std::int64_t v) noexcept {
    return v < 0 ? -v : v;
}
std::int64_t sgn_i(std::int64_t v) noexcept {
    return v > 0 ? 1 : (v < 0 ? -1 : 0);
}
std::int64_t manhattan(PlanVec a, PlanVec b) noexcept {
    return abs_i(a.x - b.x) + abs_i(a.y - b.y);
}
// q_i of a candidate's walk
PlanVec join_point(const JoinCand& q, std::int64_t i) noexcept {
    if (i <= q.jc) {
        return PlanVec{q.z.x + sgn_i(q.corner.x - q.z.x) * i, q.z.y + sgn_i(q.corner.y - q.z.y) * i};
    }
    const std::int64_t r = i - q.jc;
    return PlanVec{q.corner.x + sgn_i(q.n.x - q.corner.x) * r, q.corner.y + sgn_i(q.n.y - q.corner.y) * r};
}
// a cell of block(q) lies in the cover
bool block_touches(const StructureCover& cover, PlanVec q) noexcept {
    return cover.at(q.x - 1, q.y - 1) || cover.at(q.x, q.y - 1) || cover.at(q.x - 1, q.y) || cover.at(q.x, q.y);
}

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
    // r3 5: a plan group may take the levels -1 ... -S
    const std::int64_t sink_max = t.hold_sink_levels > 0 ? t.hold_sink_levels : levels_max;
    const bool forms = t.hold_forms == 1, cellars = t.hold_cellars == 1, things = t.hold_items == 1;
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
    std::vector<std::vector<StructureCover>> placed(static_cast<std::size_t>(std::max(sink_max, levels_max)) + 1U);  // by k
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
        for (std::int64_t k = 1; k <= sink_max && g->level == 0; ++k) {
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
        for (const StructureCover& cover : g->covers) {
            there.push_back(cover);  // the group keeps its own for the joins of r4 8.2
        }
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
    // The hub places (7.3 step 1; r3: 7.4 steps 1 and 2). A hub is the first
    // added room of its level, so its place depends only on the plan covers
    // of the level and on the hub above: all are decided here, downward
    // (9.2 item 3 needs the deepest hubbed level before any level is laid).
    // With hold_cellars 1 the cellar levels get one too (7.5).
    const std::int64_t n_r = structure_hold_rooms(t, plan.population);
    const std::int64_t n_g = structure_hold_galleries(n_r);
    const std::int64_t hs = structure_hold_hub_steps(a, t.hold_hub_permille);
    struct Hub {
        bool ok = false;
        Rect r;
        int room = 0;
    };
    std::vector<Hub> hubs(static_cast<std::size_t>(q_levels) + 1U);  // by k
    const std::int64_t hub_levels = cellars ? q_levels : q_people;
    {
        static constexpr std::array<std::array<std::int64_t, 2>, 8> SHIFT = {
            {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}}};
        std::int64_t bi = 0, bj = 0;  // B: the centre of the nearest hub above
        for (std::int64_t k = 2; k <= hub_levels; ++k) {
            const std::int64_t lam = lambda(static_cast<int>(-k));
            std::int64_t wi = 0, wj = 0, hf = hs, hr = hs;
            if (forms) {
                const std::array<std::int64_t, 2>& dir =
                    SHIFT[static_cast<std::size_t>(pick_i(ds(4096 * lam + 4091, 0), 8))];
                const std::int64_t shift =
                    t.hold_hub_shift_min +
                    pick_i(ds(4096 * lam + 4091, 1), t.hold_hub_shift_max - t.hold_hub_shift_min + 1);
                wi = bi + shift * dir[0];
                wj = bj + shift * dir[1];
                const std::int64_t cap = std::max<std::int64_t>(1, a / 2);
                if (rough) {  // a den, not a square
                    hf = std::min(cap, std::max<std::int64_t>(1, hs - 1 + pick_i(ds(4096 * lam + 4089, 0), 3)));
                    hr = std::min(cap, std::max<std::int64_t>(1, hs - 1 + pick_i(ds(4096 * lam + 4089, 1), 3)));
                } else {
                    hf = hr = std::min(cap, hs + (plan.population >= t.quarter_pop_3 ? 1 : 0));
                }
            }
            const std::vector<StructureCover>& plan_rooms = placed[static_cast<std::size_t>(k)];
            Hub& hub = hubs[static_cast<std::size_t>(k)];
            for (std::int64_t ring = 0; ring <= t.hold_hub_search && !hub.ok; ++ring) {
                for (std::int64_t dj = -ring; dj <= ring && !hub.ok; ++dj) {
                    for (std::int64_t di = -ring; di <= ring && !hub.ok; ++di) {
                        if (std::max(di < 0 ? -di : di, dj < 0 ? -dj : dj) != ring) {
                            continue;
                        }
                        const Rect r{wi + di - hf, wj + dj - hr, wi + di + hf, wj + dj + hr};
                        const std::array<std::int64_t, 4> box = structure_room_rect(en_, facing_, r);
                        const StructureCover cover = structure_cover_rect(box[0], box[1], box[2], box[3]);
                        bool free = true;
                        for (const StructureCover& other : plan_rooms) {
                            free = free && !structure_covers_overlap(cover, other);
                        }
                        if (free) {
                            hub.ok = true;
                            hub.r = r;
                            bi = wi + di;
                            bj = wj + dj;
                        }
                    }
                }
            }
            if (!hub.ok) {
                ++w_.counters.hold_bare;
            } else if (k > q_people) {
                ++w_.counters.hold_cellar_levels;
            }
        }
    }
    int upper_hub = 0;
    // the room and the way down of the hub of level -k; `first`: 8.1's order
    // (the hubs' links right after the entrance)
    const auto add_hub = [&](std::int64_t k, bool first) {
        Hub& hub = hubs[static_cast<std::size_t>(k)];
        Level& l = *level_at(static_cast<int>(-k));
        const int from = upper_hub != 0 ? upper_hub : 1;
        hub.room = add_room(l, 0, hub.r, ROOM_CIVIC_HALL, false, from);
        l.entry = hub.room;
        const int from_level = room(from).level;
        Link& link = add_link(descent_kind(from_level, l.index), LINK_OPEN, from_level, l.index, from, hub.room,
                              first ? std::array<std::int64_t, 4>{1, 0, -1, k}
                                    : std::array<std::int64_t, 4>{1, l.order, -1, 0});
        link.tree = hub.room;
        link.pts.push_back(plan_of(hub.r.f0 + hub.r.f1, hub.r.r0 + hub.r.r1));
        upper_hub = hub.room;
    };
    if (cellars) {  // 8.1: hubs first
        for (std::int64_t k = 2; k <= hub_levels; ++k) {
            if (hubs[static_cast<std::size_t>(k)].ok) {
                add_hub(k, true);
            }
        }
    }
    // 8.1: a sunk head on a hubbed level hangs from the hub of its level
    std::vector<std::vector<StructureCover>> reserved(static_cast<std::size_t>(q_levels) + 1U);  // join covers by k
    const auto hub_of = [&](int level) {
        return cellars && level < -1 ? hubs[static_cast<std::size_t>(-level)].room : 0;
    };
    const auto join_points = [&](int hub_room, PlanVec z) {
        const std::array<std::int64_t, 4> box = stored_rect(room(hub_room));
        const PlanVec n{std::min(std::max(z.x, box[0]), box[2]), std::min(std::max(z.y, box[1]), box[3])};
        return std::make_pair(n, z);
    };
    const auto reserve_join = [&](int level, PlanVec n, PlanVec z) {
        reserved[static_cast<std::size_t>(-level)].push_back(structure_cover_gallery(n, z, 2));
        ++w_.counters.hold_joined;
    };
    // The plan rooms. r3 (8.1): the plot halls in seq order (10.2), then each
    // gallery in seq order followed by its rows. r4 (8.2, hold_join_chain 1):
    // the sunk groups of a hubbed level are stored after them, per level
    // downward, in join order.
    const bool chain = cellars && t.hold_join_chain == 1;
    const auto make_hall = [&](Group& g, int parent) {
        const Part& q = *g.head;
        g.room = boxed_room(g.level, hold_box(q.pts, c), seat_use(q.use) ? ROOM_SEAT_HALL : ROOM_CIVIC_HALL, q.seq,
                            parent);
    };
    const auto make_gallery = [&](Group& g, int parent) {
        const Part& q = *g.head;
        g.room = boxed_room(g.level, hold_box(q.pts, c), ROOM_GALLERY, q.seq, parent);
        for (const Part* row : g.rows) {
            const int seq = boxed_room(g.level, hold_box(row->pts, c), ROOM_QUARTER, row->seq, g.room);
            room(seq).lots = row->use;
            g.row_rooms.push_back(seq);
        }
    };
    for (Group& g : halls) {
        if (g.level == 0) {
            continue;
        }
        const int hub = hub_of(g.level);
        if (chain && hub != 0) {
            continue;  // 8.2: stored in join order, below
        }
        make_hall(g, hub != 0 ? hub : 1);
    }
    for (Group& g : galleries) {
        if (g.level == 0) {
            continue;
        }
        const int hub = hub_of(g.level);
        if (chain && hub != 0) {
            continue;
        }
        make_gallery(g, hub != 0 ? hub : 1);
    }
    // r4 8.2: the chained joins of one hubbed level. Each sunk head is joined,
    // nearest first, to the hub or to a head already joined, by one or two
    // legs along the plan's axes that end at the first connected room they
    // meet. Plan units; no path search.
    const auto chain_level = [&](std::int64_t k) {
        const int level = static_cast<int>(-k);
        const int hub = hubs[static_cast<std::size_t>(k)].room;
        std::vector<Group*> heads;  // the r3 order: o(h) is the index
        for (Group& g : halls) {
            if (g.level == level) {
                heads.push_back(&g);
            }
        }
        for (Group& g : galleries) {
            if (g.level == level) {
                heads.push_back(&g);
            }
        }
        if (heads.empty()) {
            return;
        }
        const std::array<std::int64_t, 4> hub_box = stored_rect(room(hub));
        const StructureCover hub_cover = structure_cover_rect(hub_box[0], hub_box[1], hub_box[2], hub_box[3]);
        // the ends of a head: a hall's centroid; a gallery's first and last point
        const auto ends_of = [&c](const Group& g) {
            std::vector<PlanVec> ends;
            if (g.cls != 3) {
                ends.push_back(part_centroid(*g.head));
            } else if (g.head->pts.empty()) {
                ends.push_back(c);
            } else {
                ends.push_back(g.head->pts.front());
                const PlanVec last = g.head->pts.back();
                if (last.x != ends[0].x || last.y != ends[0].y) {
                    ends.push_back(last);
                }
            }
            return ends;
        };
        std::vector<int> connected{-1};  // P: -1 the hub, else an index of heads
        const auto anchor = [&](int p, PlanVec z) {
            if (p < 0) {
                return PlanVec{std::min(std::max(z.x, hub_box[0]), hub_box[2]),
                               std::min(std::max(z.y, hub_box[1]), hub_box[3])};
            }
            const std::vector<PlanVec> ends = ends_of(*heads[static_cast<std::size_t>(p)]);
            return ends.size() == 2U && manhattan(z, ends[1]) < manhattan(z, ends[0]) ? ends[1] : ends[0];
        };
        struct Met {
            bool any = false, loose = false;
            int a = 0;  // the first of the connected rooms met (the smallest seq)
        };
        // met(q) for head h; `joined_only` reads the connected rooms alone
        const auto met = [&](int h, PlanVec q, bool joined_only) {
            Met m;
            if (block_touches(hub_cover, q)) {
                m.any = true;
                m.a = hub;
            }
            for (std::size_t g = 0; g < heads.size(); ++g) {
                const Group& other = *heads[g];
                const bool joined = other.room != 0;
                if (static_cast<int>(g) == h || (joined_only && !joined)) {
                    continue;
                }
                for (std::size_t j = 0; j < other.covers.size(); ++j) {
                    if (!block_touches(other.covers[j], q)) {
                        continue;
                    }
                    m.any = true;
                    if (!joined) {
                        m.loose = true;
                    } else {
                        const int seq = j == 0 ? other.room : other.row_rooms[j - 1U];
                        if (m.a == 0 || seq < m.a) {
                            m.a = seq;
                        }
                    }
                }
            }
            return m;
        };
        struct Outcome {
            bool clear = false;
            std::int64_t i = 0;
            int a = 0;
        };
        const auto trial = [&](const JoinCand& q, bool forced) {
            for (std::int64_t i = 0; i <= q.d; ++i) {
                const Met m = met(q.o, join_point(q, i), forced);
                if (!m.any) {
                    continue;
                }
                return m.loose ? Outcome{false, i, 0} : Outcome{true, i, m.a};
            }
            const int p = connected[static_cast<std::size_t>(q.pos)];
            return Outcome{true, q.d, p < 0 ? hub : heads[static_cast<std::size_t>(p)]->room};
        };
        for (std::size_t left = heads.size(); left > 0; --left) {
            std::vector<JoinCand> cands;
            for (std::size_t h = 0; h < heads.size(); ++h) {
                if (heads[h]->room != 0) {
                    continue;
                }
                const std::vector<PlanVec> ends = ends_of(*heads[h]);
                for (std::size_t e = 0; e < ends.size(); ++e) {
                    for (std::size_t pos = 0; pos < connected.size(); ++pos) {
                        JoinCand q;
                        q.o = static_cast<int>(h);
                        q.e = static_cast<int>(e);
                        q.pos = static_cast<int>(pos);
                        q.z = ends[e];
                        q.n = anchor(connected[pos], q.z);
                        const std::int64_t dx = q.z.x - q.n.x, dy = q.z.y - q.n.y;
                        q.d = abs_i(dx) + abs_i(dy);
                        if (dx == 0 || dy == 0) {
                            q.corner = q.n;
                            q.jc = q.d;
                            cands.push_back(q);
                            continue;
                        }
                        // K0 leaves n along the longer span; K1 is the other corner
                        const bool wide = abs_i(dx) >= abs_i(dy);
                        q.bent = true;
                        for (int cc = 0; cc < 2; ++cc) {
                            const bool level_first = wide == (cc == 0);  // the corner (z.x, n.y)
                            q.c = cc;
                            q.corner = level_first ? PlanVec{q.z.x, q.n.y} : PlanVec{q.n.x, q.z.y};
                            q.jc = level_first ? abs_i(dy) : abs_i(dx);
                            cands.push_back(q);
                        }
                    }
                }
            }
            std::stable_sort(cands.begin(), cands.end(), [](const JoinCand& x, const JoinCand& y) {
                if (x.d != y.d) {
                    return x.d < y.d;
                }
                if (x.o != y.o) {
                    return x.o < y.o;
                }
                if (x.e != y.e) {
                    return x.e < y.e;
                }
                if (x.pos != y.pos) {
                    return x.pos < y.pos;
                }
                return x.c < y.c;
            });
            const JoinCand* chosen = nullptr;
            Outcome out;
            for (const JoinCand& q : cands) {
                out = trial(q, false);
                if (out.clear) {
                    chosen = &q;
                    break;
                }
            }
            if (chosen == nullptr) {  // forced: the first candidate, past the rooms not yet joined
                chosen = &cands.front();
                out = trial(*chosen, true);
            }
            Group& g = *heads[static_cast<std::size_t>(chosen->o)];
            g.join_a = out.a;
            g.join_pts.push_back(join_point(*chosen, out.i));
            if (chosen->bent && chosen->jc > 0 && chosen->jc < out.i) {
                g.join_pts.push_back(chosen->corner);
            }
            g.join_pts.push_back(chosen->z);
            for (std::size_t i = 1; i < g.join_pts.size(); ++i) {
                // the join cover: the cells that touch a lattice point of a leg
                reserved[static_cast<std::size_t>(k)].push_back(
                    structure_cover_gallery(g.join_pts[i - 1U], g.join_pts[i], 2));
            }
            ++w_.counters.hold_joined;
            if (g.cls == 3) {
                make_gallery(g, out.a);
            } else {
                make_hall(g, out.a);
            }
            connected.push_back(chosen->o);
        }
    };
    if (chain) {
        for (std::int64_t k = 2; k <= q_levels; ++k) {
            if (hubs[static_cast<std::size_t>(k)].room != 0) {
                chain_level(k);
            }
        }
    }
    // H3 and 10.7 read the halls in the r3 order, whatever their seq (8.2)
    int named = 0;  // the hall 10.1 and 10.2 would name the great hall
    for (const Group& g : halls) {
        if (g.room == 0) {
            continue;
        }
        if (g.head->use == 10 && named == 0) {
            named = g.room;
        }
        if (seat_use(g.head->use) && seat_hall_ == 0) {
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
            const bool first = std::find(served.begin(), served.end(), b) == served.end();
            if (loop || g->level == -1) {
                Link& link = add_link(LINK_TUNNEL, LINK_OPEN, g->level, g->level, loop ? b : 1, b, {1, 0, 0, q.seq});
                link.part = q.seq;
                link.width = static_cast<int>(q.width);
                if (!loop && first) {
                    link.tree = b;
                    served.push_back(b);
                }
                continue;
            }
            if (const int hub = hub_of(g->level); hub != 0 && chain) {
                // 8.2: one link for each hall tunnel, all with one geometry
                Link& link = add_link(LINK_PASSAGE, LINK_OPEN, g->level, g->level, g->join_a, b, {1, 0, 0, q.seq});
                link.part = q.seq;
                link.pts = g->join_pts;
                if (first) {
                    link.tree = b;
                    served.push_back(b);
                }
                continue;
            }
            if (const int hub = hub_of(g->level); hub != 0) {
                // 8.1: a join, one for each hall tunnel; the first is the tree link
                const std::pair<PlanVec, PlanVec> nz = join_points(hub, part_centroid(*g->head));
                Link& link = add_link(LINK_PASSAGE, LINK_OPEN, g->level, g->level, hub, b, {1, 0, 0, q.seq});
                link.part = q.seq;
                link.pts.push_back(nz.first);
                link.pts.push_back(nz.second);
                if (first) {
                    link.tree = b;
                    served.push_back(b);
                    reserve_join(g->level, nz.first, nz.second);
                }
                continue;
            }
            // a hall that sank: its tunnel is a way down from the gate hall
            Link& link = add_link(descent_kind(-1, g->level), LINK_OPEN, -1, g->level, 1, b, {1, 0, 0, q.seq});
            link.part = q.seq;
            link.pts.push_back(part_centroid(*g->head));
            if (first) {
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
        const int hub = hub_of(g.level);
        if (g.level == -1) {
            Link& link = add_link(LINK_TUNNEL, LINK_OPEN, -1, -1, 1, g.room, {1, 0, 1, gi});
            link.part = q.seq;
            link.width = static_cast<int>(q.width);
            link.tree = g.room;
        } else if (hub != 0 && chain) {  // 8.2
            Link& link = add_link(LINK_PASSAGE, LINK_OPEN, g.level, g.level, g.join_a, g.room, {1, 0, 1, gi});
            link.tree = g.room;
            link.pts = g.join_pts;
        } else if (hub != 0) {
            const std::pair<PlanVec, PlanVec> nz = join_points(hub, q.pts.empty() ? c : q.pts.front());
            Link& link = add_link(LINK_PASSAGE, LINK_OPEN, g.level, g.level, hub, g.room, {1, 0, 1, gi});
            link.tree = g.room;
            link.pts.push_back(nz.first);
            link.pts.push_back(nz.second);
            reserve_join(g.level, nz.first, nz.second);
        } else {
            Link& link = add_link(descent_kind(-1, g.level), LINK_OPEN, -1, g.level, 1, g.room, {1, 0, 1, gi});
            link.tree = g.room;
            link.pts.push_back(q.pts.empty() ? c : q.pts.front());
        }
        for (std::size_t j = 0; j < g.rows.size(); ++j) {
            const Part* row = g.rows[j];
            const int seq = g.row_rooms[j];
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
    // 7.4: the reach box T of the hall level, in steps of the local frame
    std::int64_t tf0 = 0, tf1 = 0, tr0 = 0, tr1 = 0;
    {
        bool any = false;
        std::int64_t f0 = 0, f1 = 0, r0 = 0, r1 = 0;
        for (const Room& r : rooms_) {
            if (r.level != -1 || !r.boxed) {
                continue;
            }
            const PlanVec p0 = local_of(PlanVec{r.box[0], r.box[1]}), p1 = local_of(PlanVec{r.box[2], r.box[3]});
            const std::int64_t lf0 = std::min(p0.x, p1.x), lf1 = std::max(p0.x, p1.x);
            const std::int64_t lr0 = std::min(p0.y, p1.y), lr1 = std::max(p0.y, p1.y);
            f0 = any ? std::min(f0, lf0) : lf0;
            f1 = any ? std::max(f1, lf1) : lf1;
            r0 = any ? std::min(r0, lr0) : lr0;
            r1 = any ? std::max(r1, lr1) : lr1;
            any = true;
        }
        tf0 = plan_div(f0, 2);
        tf1 = plan_div(f1 + 1, 2);
        tr0 = plan_div(r0, 2);
        tr1 = plan_div(r1 + 1, 2);
    }
    const auto reach = [&](const Rect& p, int dir) {
        switch (dir) {
            case 0: return std::max<std::int64_t>(0, tf1 - p.f1);
            case 2: return std::max<std::int64_t>(0, p.f0 - tf0);
            case 1: return std::max<std::int64_t>(0, tr1 - p.r1);
            default: return std::max<std::int64_t>(0, p.r0 - tr0);
        }
    };
    // 7.4 step 5: room sizes from the hold's own rows (lower medians)
    std::int64_t ref_long = 0, ref_deep = 0;
    {
        std::vector<std::int64_t> longs, shorts;
        for (const Room& r : rooms_) {
            if (r.boxed && r.part > 0 && r.role == ROOM_QUARTER) {
                const std::int64_t du = r.box[2] - r.box[0], dv = r.box[3] - r.box[1];
                longs.push_back(std::max(du, dv));
                shorts.push_back(std::min(du, dv));
            }
        }
        if (longs.empty()) {
            ref_long = std::min(t.hold_row_long_max, k_.sc(k_.k.room_max));
            ref_deep = std::min(t.hold_row_deep_max, k_.sc(k_.k.room_min));
        } else {
            std::stable_sort(longs.begin(), longs.end());
            std::stable_sort(shorts.begin(), shorts.end());
            const std::size_t mid = (longs.size() - 1U) / 2U;
            ref_long = std::min(t.hold_row_long_max, std::max<std::int64_t>(2, (longs[mid] + 1) / 2));
            ref_deep = std::min(t.hold_row_deep_max, std::max<std::int64_t>(1, (shorts[mid] + 1) / 2));
        }
    }
    // 9.2 item 3: the strongroom lies on the deepest hubbed level when some
    // prize of a member site would lie in a hall (10.7). The horror's chamber
    // is laid with the delving levels, after the added levels: a prize is
    // read as bound for it when the hold has a sealed deep warren and the
    // site's occupant is of type 2 or 3.
    std::int64_t strong_level = 0;
    if (things) {
        const bool sealed = w_.warren_depth(p_.owner) > 0 && w_.warren_seal(p_.owner) != 0;
        bool wanted = false;
        for (const std::int64_t x : p_.covered) {
            const Occupant q = w_.occupant(x);
            const bool in_horror = sealed && (q.type == 2 || q.type == 3);
            wanted = wanted || (!in_horror && w_.prize_count(x) > 0);
        }
        for (std::int64_t k = 2; wanted && k <= hub_levels; ++k) {
            if (hubs[static_cast<std::size_t>(k)].ok) {
                strong_level = k;
            }
        }
    }
    // H4 (7.3; r3: 7.4, 7.5): the added levels, downward
    struct Leg {
        int room = 0, dir = 0;
        std::int64_t len = 0;
    };
    int form_above = 0;  // the form of the nearest hubbed population level above
    for (std::int64_t k = 2; k <= hub_levels; ++k) {
        if (!hubs[static_cast<std::size_t>(k)].ok) {
            continue;
        }
        if (!cellars) {
            add_hub(k, false);
        }
        Level& l = *level_at(static_cast<int>(-k));
        const int hub = hubs[static_cast<std::size_t>(k)].room;
        const bool cellar = k > q_people;
        const std::vector<StructureCover>& plan_rooms = placed[static_cast<std::size_t>(k)];
        const std::vector<StructureCover>& joins = reserved[static_cast<std::size_t>(k)];
        const auto fits_here = [&](const Rect& r) {
            // 7.3: (a) and (b) among the added rooms of the level. A plan room
            // has no local rectangle (Rect{} at the origin, which would read
            // as overlapping any candidate that straddles it); its cover is
            // tested below, and so are the join covers of 8.1.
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
            for (const StructureCover& other : joins) {
                if (structure_covers_overlap(cover, other)) {
                    return false;
                }
            }
            return true;
        };
        std::vector<Leg> laid;  // placement order
        const std::int64_t rho = pick_i(ds(4096 * lambda(l.index) + 4092, 0), 4);
        const std::int64_t span_n = std::max<std::int64_t>(1, k_.k.span_max - k_.k.span_min + 1);
        // a leg in direction `dir` off `parent` at slide s, tried at len,
        // len div 2 and len div 4
        const auto try_leg = [&](int idx, int parent, int dir, std::int64_t s, std::int64_t len) {
            for (const std::int64_t ell : {len, len / 2, len / 4}) {
                if (ell < 2) {
                    continue;
                }
                const bool along_f = dir == 0 || dir == 2;
                const std::int64_t wf = along_f ? ell : 1, wr = along_f ? 1 : ell;
                const Try tr = attach(room(parent).r, wf, wr, dir, 0, s);
                if (!fits_here(tr.c)) {
                    continue;
                }
                const int seq = add_room(l, idx, tr.c, ROOM_GALLERY, false, parent);
                join(l, parent, seq, tr, LINK_OPEN, false);
                laid.push_back(Leg{seq, dir, ell});
                return laid.back();
            }
            ++w_.counters.rooms_dropped;
            return Leg{};
        };
        const auto centred = [&](int parent, int dir) {
            const Rect pr = room(parent).r;
            return dir == 0 || dir == 2 ? plan_div(pr.wr() - 1, 2) : plan_div(pr.wf() - 1, 2);
        };
        const auto kit_len = [&](int idx) {
            return k_.sc(k_.k.span_min + pick_i(ds(key(l, idx), 0), span_n));
        };
        // 7.4 len(e, lo, hi, base)
        const auto leg_len = [&](int idx, std::int64_t e, std::int64_t lo, std::int64_t hi, bool kit) {
            const std::int64_t pm = lo + pick_i(ds(key(l, idx), 1), hi - lo + 1);
            const std::int64_t base = kit ? kit_len(idx) : k_.sc(k_.k.span_min);
            const std::int64_t far = (((e * t.hold_reach_permille) / 1000) * pm) / 1000;
            return std::min(t.hold_leg_max, std::max(base, far));
        };
        // the slide of a leg hung from the far end of leg p
        const auto far_end = [](const Leg& p) { return p.dir == 0 || p.dir == 1 ? p.len - 1 : std::int64_t{0}; };
        std::int64_t rooms_n = n_r;
        bool chambers = false;
        if (cellar) {
            // 7.5: two arms of one leg each, of kit length, and chambers
            for (int j = 0; j < 2; ++j) {
                const int idx = 3 * j + 1;
                const int dir = static_cast<int>((rho + 2 * j) % 4);
                try_leg(idx, hub, dir, centred(hub, dir), std::min(t.hold_leg_max, kit_len(idx)));
            }
            rooms_n = t.hold_cellar_rooms;
            chambers = true;
        } else if (!forms) {
            // 7.3 step 2: the galleries, on the hub's sides
            for (std::int64_t j = 0; j < n_g; ++j) {
                const int idx = static_cast<int>(1 + j);
                const int dir = static_cast<int>((j + rho) % 4);
                try_leg(idx, hub, dir, centred(hub, dir), kit_len(idx));
            }
        } else {
            // 7.4 steps 3 and 4: the form and its arms
            static constexpr std::array<std::int64_t, 4> SIDE = {0, 2, 1, 3};
            int form = 0;
            if (form_above == 0) {
                form = (rough ? 3 : 1) + static_cast<int>(pick_i(ds(4096 * lambda(l.index) + 4090, 0), 2));
            } else {
                form = rough ? (form_above == 3 ? 4 : 3) : (form_above == 1 ? 2 : 1);
            }
            form_above = form;
            const auto side_of = [&](std::int64_t j) {
                return static_cast<int>((rho + SIDE[static_cast<std::size_t>(j)]) % 4);
            };
            std::array<std::array<Leg, 4>, 4> legs{};  // [arm][m], m = 1 .. 3
            int turn_0 = -1;
            for (std::int64_t j = 0; j < n_g; ++j) {
                const auto arm = static_cast<std::size_t>(j);
                const int side = side_of(j);
                const int idx1 = static_cast<int>(3 * j + 1);
                if (form == 1 || (form == 2 && j < 2)) {
                    const std::int64_t len =
                        leg_len(idx1, reach(room(hub).r, side), form == 1 ? 700 : 800, 1000, true);
                    legs[arm][1] = try_leg(idx1, hub, side, centred(hub, side), len);
                } else if (form == 2) {
                    // a cross gallery at the far end of an axis leg
                    const Leg parent = legs[static_cast<std::size_t>(j % 2)][1];
                    if (parent.room == 0) {
                        ++w_.counters.rooms_dropped;
                        continue;
                    }
                    const int dir = static_cast<int>(
                        (side_of(j % 2) + 1 + 2 * pick_i(ds(key(l, idx1), 2), 2)) % 4);
                    const std::int64_t len = leg_len(idx1, reach(room(parent.room).r, dir), 500, 1000, true);
                    legs[arm][1] = try_leg(idx1, parent.room, dir, far_end(parent), len);
                } else if (form == 3 || j < 2) {
                    // an arm that turns: two legs, three in a run or when n_g = 2
                    const int count = form == 4 || n_g == 2 ? 3 : 2;
                    const std::array<std::array<std::int64_t, 2>, 3> pm =
                        form == 3 ? std::array<std::array<std::int64_t, 2>, 3>{{{400, 700}, {500, 1000}, {500, 1000}}}
                                  : std::array<std::array<std::int64_t, 2>, 3>{{{300, 600}, {400, 800}, {600, 1000}}};
                    const Rect hr = room(hub).r;
                    const std::int64_t lateral = side == 0 || side == 2 ? hr.wr() : hr.wf();
                    const std::int64_t slide = pick_i(ds(key(l, idx1), 3), lateral);
                    const Leg one = try_leg(idx1, hub, side, slide,
                                            leg_len(idx1, reach(hr, side), pm[0][0], pm[0][1], false));
                    legs[arm][1] = one;
                    if (one.room == 0) {
                        w_.counters.rooms_dropped += count - 1;
                        continue;
                    }
                    const int idx2 = idx1 + 1;
                    const Rect r1 = room(one.room).r;
                    int turn = 0;
                    if (j == 1 && legs[0][2].room != 0) {
                        turn = (turn_0 + 2) % 4;  // a Z, not a U
                    } else {
                        const std::int64_t plus = reach(r1, (side + 1) % 4), minus = reach(r1, (side + 3) % 4);
                        turn = plus > minus   ? (side + 1) % 4
                               : plus < minus ? (side + 3) % 4
                                              : static_cast<int>((side + 1 + 2 * pick_i(ds(key(l, idx2), 2), 2)) % 4);
                    }
                    const Leg two = try_leg(idx2, one.room, turn, far_end(one),
                                            leg_len(idx2, reach(r1, turn), pm[1][0], pm[1][1], false));
                    legs[arm][2] = two;
                    if (two.room == 0) {
                        w_.counters.rooms_dropped += count - 2;
                        continue;
                    }
                    if (j == 0) {
                        turn_0 = turn;
                    }
                    if (count == 3) {
                        const int idx3 = idx1 + 2;
                        legs[arm][3] = try_leg(idx3, two.room, side, far_end(two),
                                               leg_len(idx3, reach(room(two.room).r, side), pm[2][0], pm[2][1], false));
                    }
                } else {
                    // a spur off a run's arm, at a drawn place
                    const std::array<Leg, 4>& of = legs[static_cast<std::size_t>(j % 2)];
                    const bool off_two = of[2].room != 0;
                    const Leg parent = off_two ? of[2] : of[1];
                    if (parent.room == 0) {
                        ++w_.counters.rooms_dropped;
                        continue;
                    }
                    const int dir = static_cast<int>(
                        (side_of(j % 2) + (off_two ? 0 : 1) + 2 * pick_i(ds(key(l, idx1), 2), 2)) % 4);
                    const std::int64_t slide = pick_i(ds(key(l, idx1), 3), parent.len);
                    legs[arm][1] = try_leg(idx1, parent.room, dir, slide,
                                           leg_len(idx1, reach(room(parent.room).r, dir), 300, 700, false));
                }
            }
        }
        // the quarter rooms (7.3 step 3; 7.4 step 6) or chambers (7.5), off
        // the legs' long sides (off the hub when none was laid)
        const bool sized = forms && !cellar;  // 7.4 step 6: sizes from the hold's rows, two rounds
        for (std::int64_t m = 0; m < rooms_n; ++m) {
            const int idx = static_cast<int>(forms || cellar ? 16 + m : n_g + 1 + m);
            const std::int64_t b = key(l, idx);
            std::int64_t along = 0, deep = 0;
            std::pair<std::int64_t, std::int64_t> size{0, 0};
            if (sized) {
                along = std::max<std::int64_t>(2, (ref_long * (500 + pick_i(ds(b, 0), 701))) / 1000);
                // r4 7.4: a rough den is at least hold_den_deep_min steps deep
                const std::int64_t least = rough ? t.hold_den_deep_min : 1;
                deep = std::max(least, (ref_deep * (600 + pick_i(ds(b, 1), 601))) / 1000);
            } else {
                size = size_of(l, idx, false);
            }
            bool done = false;
            for (int round = 0; round < (sized ? 2 : 1) && !done; ++round) {
                const std::int64_t along_r = round == 0 ? along : std::max<std::int64_t>(2, along / 2);
                for (std::int64_t at = 0; at < t.attempts && !done; ++at) {
                    int parent = hub;
                    int sigma = 0;
                    std::int64_t cut = along_r;
                    if (laid.empty()) {
                        sigma = static_cast<int>(pick_i(dg(b, 8 * at + 2), 4));
                    } else {
                        const Leg& g =
                            laid[static_cast<std::size_t>(pick_i(dg(b, 8 * at + 1), static_cast<std::int64_t>(laid.size())))];
                        parent = g.room;
                        sigma = static_cast<int>((g.dir == 0 || g.dir == 2 ? 1 : 0) + 2 * pick_i(dg(b, 8 * at + 2), 2));
                        cut = std::min(cut, g.len);
                    }
                    std::int64_t wf = size.first, wr = size.second;
                    if (sized) {
                        wf = sigma == 1 || sigma == 3 ? cut : deep;
                        wr = sigma == 1 || sigma == 3 ? deep : cut;
                    }
                    const Rect pr = room(parent).r;
                    const auto [lo, hi] = slide_range(pr, wf, wr, sigma);
                    const Try tr = attach(pr, wf, wr, sigma, 0, lo + pick_i(dg(b, 8 * at + 4), hi - lo + 1));
                    if (!fits_here(tr.c)) {
                        continue;
                    }
                    const int seq = add_room(l, idx, tr.c, chambers ? ROOM_CHAMBER : ROOM_QUARTER, false, parent);
                    if (!chambers) {
                        room(seq).lots = static_cast<int>(std::max<std::int64_t>(1, (wf * wr) / HOLD_LOT_STEPS));
                    }
                    join(l, parent, seq, tr, LINK_OPEN, false);
                    done = true;
                }
            }
            if (!done) {
                ++w_.counters.rooms_dropped;
            }
        }
        // 9.2 item 3: the strongroom, off the deepest leg of the level
        if (k == strong_level) {
            int parent = hub;
            for (const Leg& g : laid) {
                if (parent == hub || room(g.room).depth >= room(parent).depth) {
                    parent = g.room;  // the larger seq of equals
                }
            }
            const std::int64_t v = k_.sc(k_.k.vault);
            const std::int64_t b = key(l, 60);
            for (std::int64_t at = 0; at < t.attempts && strongroom_ == 0; ++at) {
                const int sigma = static_cast<int>(pick_i(dg(b, 8 * at + 2), 4));
                const Rect pr = room(parent).r;
                const auto [lo, hi] = slide_range(pr, v, v, sigma);
                const Try tr = attach(pr, v, v, sigma, 0, lo + pick_i(dg(b, 8 * at + 4), hi - lo + 1));
                if (!fits_here(tr.c)) {
                    continue;
                }
                strongroom_ = add_room(l, 60, tr.c, ROOM_VAULT, true, parent);
                join(l, parent, strongroom_, tr, LINK_OPEN, false);
                ++w_.counters.hold_strongrooms;
            }
        }
        // loops among the added rooms (plan rooms are boxed and take none)
        if (forms && rough) {
            loops(l, t.hold_rough_loops, t.hold_rough_loop_permille);
        } else {
            loops(l);
        }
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
