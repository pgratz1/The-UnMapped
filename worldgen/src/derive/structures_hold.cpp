// P6-09 10: a hold. The plan's halls below get a level and a room each, the
// hall under the gate is added, quarters lie on up to three levels and the
// deep warren below them is laid as a mine.

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

#include "structures_internal.hpp"

namespace worldgen::derive::structures_detail {

std::array<std::int64_t, 4> hold_box(const std::vector<PlanVec>& pts, PlanVec fallback) noexcept {
    std::array<std::int64_t, 4> b{fallback.x, fallback.y, fallback.x, fallback.y};
    for (std::size_t i = 0; i < pts.size(); ++i) {
        if (i == 0) {
            b = {pts[0].x, pts[0].y, pts[0].x, pts[0].y};
            continue;
        }
        b[0] = std::min(b[0], pts[i].x);
        b[1] = std::min(b[1], pts[i].y);
        b[2] = std::max(b[2], pts[i].x);
        b[3] = std::max(b[3], pts[i].y);
    }
    if (b[2] == b[0]) {  // an axis-aligned gallery: one metre wide
        ++b[2];
    }
    if (b[3] == b[1]) {
        ++b[3];
    }
    return b;
}

// 10.1: a = max(2, (min(hall_m, isqrt(m2) * 707 div 1000) div 2) * 2).
std::int64_t hold_gate_half(const PlanInfo& plan, std::int64_t hall_m) noexcept {
    std::int64_t m2 = -1;
    for (const int kind : {PART_SURFACE, PART_FOOTPRINT}) {
        for (const Part& q : plan.parts) {
            if (q.kind != kind) {
                continue;
            }
            for (const PlanVec& v : q.pts) {
                const std::int64_t d2 = plan_len2(v - plan.c);
                m2 = m2 < 0 ? d2 : std::min(m2, d2);
            }
            break;
        }
        if (m2 >= 0) {
            break;
        }
    }
    const std::int64_t reach = plan_isqrt(std::max<std::int64_t>(0, m2)) * 707 / 1000;
    return std::max<std::int64_t>(2, (std::min(hall_m, reach) / 2) * 2);
}

namespace {

std::array<std::int64_t, 4> bounding_box(const std::vector<PlanVec>& pts, PlanVec fallback) noexcept {
    return hold_box(pts, fallback);
}

}  // namespace

void Maker::make_hold() {
    const PlanInfo& plan = *p_.plan;
    const StructuresTuning& t = w_.in.tuning;
    if (t.hold_rich == 1) {  // P6-09d 3: H1 to H5 replace 10.1 to 10.5
        make_hold_rich();
        return;
    }
    top_ = -1;
    base_ = 0;
    const PlanVec c = plan.c;
    // the galleries and the levels of the quarters
    std::vector<const Part*> galleries;
    bool below_square = false;
    for (const Part& q : plan.parts) {
        if (q.kind == PART_TUNNEL && q.use == TUNNEL_GALLERY) {
            galleries.push_back(&q);
        }
        if (q.kind == PART_PLOT && q.below && q.use == 10) {
            below_square = true;
        }
    }
    const auto g_count = static_cast<std::int64_t>(galleries.size());
    const std::int64_t q_levels =
        std::min({t.quarter_levels_max,
                  std::int64_t{1} + (plan.population >= t.quarter_pop_2 ? 1 : 0) +
                      (plan.population >= t.quarter_pop_3 ? 1 : 0),
                  g_count});
    add_level(-1, 0, LEVEL_HALL, FAMILY_HOLD, 0, false);
    for (std::int64_t k = 2; k <= q_levels; ++k) {
        add_level(static_cast<int>(-k), 0, LEVEL_QUARTER, FAMILY_HOLD, 0, false);
    }
    const auto boxed_room = [this](int level, const std::array<std::int64_t, 4>& box, int role, int part) {
        Level& l = *level_at(level);
        const int seq = add_room(l, l.next_i++, Rect{}, role, false, level == -1 && !rooms_.empty() ? 1 : 0);
        Room& r = room(seq);
        r.boxed = true;
        r.box = box;
        r.part = part;
        if (seq != 1) {
            r.parent = 1;
        }
        return seq;
    };
    // 10.1
    const std::int64_t a = hold_gate_half(plan, k_.hall_m);
    boxed_room(-1, {c.x - a, c.y - a, c.x + a, c.y + a}, below_square ? ROOM_ENTRY : ROOM_GREAT_HALL, 0);
    if (!below_square) {
        great_hall_ = 1;
    }
    {
        Link& link = add_link(LINK_ENTRANCE, LINK_OPEN, 0, -1, 0, 1, {0, 0, 0, 0});
        link.tree = 1;
        link.pts.push_back(c);
    }
    // 10.2
    std::vector<std::pair<int, int>> plot_rooms;  // (plot seq, room)
    for (const Part& q : plan.parts) {
        if (q.kind != PART_PLOT || !q.below) {
            continue;
        }
        // A below plot that no hall tunnel serves gets no room: it could not
        // be reached (ST7).
        bool has_tunnel = false;
        for (const Part& tunnel : plan.parts) {
            has_tunnel = has_tunnel || (tunnel.kind == PART_TUNNEL && tunnel.use == TUNNEL_HALL && tunnel.ref == q.seq);
        }
        if (!has_tunnel) {
            continue;
        }
        const int role = q.use == 10 ? ROOM_GREAT_HALL
                                     : (q.use == 11 || q.use == 27 || q.use == 30 || q.use == 31 ? ROOM_SEAT_HALL
                                                                                                 : ROOM_CIVIC_HALL);
        const int seq = boxed_room(-1, bounding_box(q.pts, c), role, q.seq);
        plot_rooms.emplace_back(q.seq, seq);
        if (role == ROOM_GREAT_HALL && great_hall_ == 0) {
            great_hall_ = seq;
        }
        if (role == ROOM_SEAT_HALL && seat_hall_ == 0) {
            seat_hall_ = seq;
        }
    }
    if (great_hall_ == 0) {
        great_hall_ = 1;
    }
    const auto room_of_plot = [&plot_rooms](std::int64_t plot) {
        for (const auto& [part, seq] : plot_rooms) {
            if (part == plot) {
                return seq;
            }
        }
        return 0;
    };
    std::vector<int> served;
    for (const Part& q : plan.parts) {
        if (q.kind != PART_TUNNEL || (q.use != TUNNEL_HALL && q.use != TUNNEL_LOOP)) {
            continue;
        }
        const int b = room_of_plot(q.ref);
        if (b == 0) {
            continue;
        }
        const bool loop = q.use == TUNNEL_LOOP;
        Link& link = add_link(LINK_TUNNEL, LINK_OPEN, -1, -1, loop ? b : 1, b, {1, 0, 0, q.seq});
        link.part = q.seq;
        link.width = static_cast<int>(q.width);
        if (!loop && std::find(served.begin(), served.end(), b) == served.end()) {
            link.tree = b;
            served.push_back(b);
        }
    }
    // 10.3
    for (std::int64_t g = 0; g < g_count; ++g) {
        const Part& q = *galleries[static_cast<std::size_t>(g)];
        const int level = static_cast<int>(-1 - (g % std::max<std::int64_t>(1, q_levels)));
        const int seq = boxed_room(level, bounding_box(q.pts, c), ROOM_QUARTER, q.seq);
        std::int64_t lots = 0;
        for (const Part& row : plan.parts) {
            if (row.kind == PART_LOT_ROW && row.ref == q.seq) {
                lots += row.use;
            }
        }
        room(seq).lots = static_cast<int>(lots);
        if (level == -1) {
            Link& link = add_link(LINK_TUNNEL, LINK_OPEN, -1, -1, 1, seq, {1, 0, 1, g});
            link.part = q.seq;
            link.width = static_cast<int>(q.width);
            link.tree = seq;
        } else {
            const int kind =
                level != -2 ? LINK_SHAFT : (k_.descent == 1 ? LINK_STAIR : (k_.descent == 2 ? LINK_SHAFT : LINK_RAMP));
            Link& link = add_link(kind, LINK_OPEN, -1, level, 1, seq, {1, 0, 1, g});
            link.tree = seq;
            link.pts.push_back(q.pts.empty() ? c : q.pts.front());
        }
    }
    // 10.5
    const std::int64_t depth = w_.warren_depth(p_.owner);
    const std::int64_t seal = depth > 0 ? w_.warren_seal(p_.owner) : 0;
    std::optional<PlanVec> from = PlanVec{0, 0};
    int from_room = 1;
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
            const int kind =
                low.index != -2 ? LINK_SHAFT : (k_.descent == 1 ? LINK_STAIR : (k_.descent == 2 ? LINK_SHAFT : LINK_RAMP));
            Link& link = add_link(kind, LINK_OPEN, -1, low.index, 1, low.entry, {1, low.order, -1, 0});
            link.tree = low.entry;
            link.pts.push_back(c);
            room(low.entry).parent = 1;
        } else {
            descend(levels_[upper], from_room, *from, levels_[at]);
        }
        const std::pair<int, PlanVec> d = descent_of(levels_[at]);
        from_room = d.first;
        from = d.second;
        upper = at;
    }
}

}  // namespace worldgen::derive::structures_detail
