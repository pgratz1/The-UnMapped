// P6-09 6: entrances on real ground (at a plot, in the wild, a hold's gate),
// the grounding of a built footprint (7.5) and the mouth of a way-in burrow
// (9.6 step 1). Integer rules; every scan is a total order.

#include <algorithm>
#include <cstdint>
#include <optional>

#include "structures_internal.hpp"

namespace worldgen::derive::structures_detail {

PlanVec part_centroid(const Part& q) noexcept {
    std::int64_t su = 0, sv = 0;
    for (const PlanVec& p : q.pts) {
        su += p.x;
        sv += p.y;
    }
    const auto n = static_cast<std::int64_t>(q.pts.size());
    return n == 0 ? PlanVec{} : PlanVec{plan_rnd(su, n), plan_rnd(sv, n)};
}

namespace {

PlanVec centroid(const Part& q) noexcept {
    return part_centroid(q);
}

PlanVec cell_centre(std::int64_t cell, std::int64_t n) noexcept {
    return PlanVec{16 * (cell % n) + 8, 16 * (cell / n) + 8};
}

}  // namespace

PlanVec Maker::plan_of(std::int64_t a, std::int64_t b) const noexcept {
    return structure_local_to_plan(en_, facing_, a, b);
}

PlanVec Maker::map_of(std::int64_t a, std::int64_t b) const noexcept {
    return o_ + plan_of(a, b);
}

PlanVec Maker::local_of(PlanVec p) const noexcept {
    const PlanVec f = structure_cardinal(facing_ + 2), r = structure_cardinal(facing_ + 3);
    const PlanVec d = p - en_;
    return PlanVec{d.x * f.x + d.y * f.y, d.x * r.x + d.y * r.y};
}

int Maker::downhill(PlanVec at) const noexcept {
    int best = 0;
    std::int64_t best_h = 0;
    for (int k = 0; k < 4; ++k) {
        const PlanVec v = structure_cardinal(k);
        const std::int64_t h = w_.height(PlanVec{at.x + 16 * v.x, at.y + 16 * v.y});
        if (k == 0 || h < best_h) {
            best = k;
            best_h = h;
        }
    }
    return best;
}

// 6.1
void Maker::entrance_plot() {
    const PlanInfo& plan = *p_.plan;
    const SiteFact& f = *w_.site(p_.owner);
    o_ = plan.o;
    row_.anchor_x = plan.row->anchor_x;
    row_.anchor_y = plan.row->anchor_y;
    row_.plan = plan.row->id;
    row_.part = p_.part;
    const Part* plot = plan.part(p_.part);
    en_ = plot != nullptr ? centroid(*plot) : plan.c;
    int phi = 0;
    if (p_.type == ST_MINE) {
        const PlanVec m{16 * f.x + 8, 16 * f.y + 8};
        phi = structure_card(m - (o_ + en_));
    } else {
        phi = structure_card(en_ - plan.c);
    }
    facing_ = (phi + 2) % 4;
    row_.road = 0;
    row_.entry = p_.parent != 0 ? ENTRY_PARENT : (plot != nullptr && plot->below ? ENTRY_BELOW_PLOT : ENTRY_PLOT);
}

// 6.2
void Maker::entrance_wild() {
    const SiteFact& f = *w_.site(p_.owner);
    const StructuresTuning& t = w_.in.tuning;
    o_ = PlanVec{16 * f.x + 8, 16 * f.y + 8};
    row_.anchor_x = f.x;
    row_.anchor_y = f.y;
    row_.plan = 0;
    row_.part = 0;
    // 1. the ground
    en_ = PlanVec{0, 0};
    bool found = false;
    for (std::int64_t ring = 0; ring <= t.entry_search && !found; ++ring) {
        for (std::int64_t j = -ring; j <= ring && !found; ++j) {
            for (std::int64_t i = -ring; i <= ring && !found; ++i) {
                if (std::max(i < 0 ? -i : i, j < 0 ? -j : j) != ring) {
                    continue;
                }
                const PlanVec p{o_.x + 2 * i, o_.y + 2 * j};
                if (w_.in_map(p) && !w_.wet(p) && !w_.in_footprint(p, f.settlement)) {
                    en_ = PlanVec{2 * i, 2 * j};
                    found = true;
                }
            }
        }
    }
    if (!found) {
        ++w_.counters.entry_unplaced;
    }
    // 2. the approach
    const PlanVec at = o_ + en_;
    const std::int64_t n = w_.in.n;
    const std::int64_t cx = std::min(n - 1, std::max<std::int64_t>(0, plan_div(at.x, 16)));
    const std::int64_t cy = std::min(n - 1, std::max<std::int64_t>(0, plan_div(at.y, 16)));
    std::int64_t best_d2 = -1, best_road = 0;
    PlanVec best_to{};
    for (const PlanRoad& r : w_.in.roads) {
        if (r.kind == 4 || r.built_year > w_.in.end_year) {
            continue;
        }
        std::size_t skip_lo = 1, skip_hi = 0;  // a ferry's water crossing
        if (r.ferry) {
            const auto a = std::find(r.cells.begin(), r.cells.end(), (*r.ferry)[1]);
            const auto b = std::find(r.cells.begin(), r.cells.end(), (*r.ferry)[2]);
            if (a != r.cells.end() && b != r.cells.end()) {
                skip_lo = static_cast<std::size_t>(std::min(a, b) - r.cells.begin());
                skip_hi = static_cast<std::size_t>(std::max(a, b) - r.cells.begin());
            }
        }
        for (std::size_t i = 0; i < r.cells.size(); ++i) {
            if (i >= skip_lo && i <= skip_hi) {
                continue;
            }
            const std::int64_t cell = r.cells[i];
            const std::int64_t dx = cell % n - cx, dy = cell / n - cy;
            if (dx > t.road_reach_cells || -dx > t.road_reach_cells || dy > t.road_reach_cells ||
                -dy > t.road_reach_cells) {
                continue;
            }
            const PlanVec c = cell_centre(cell, n);
            const std::int64_t d2 = plan_len2(c - at);
            if (best_d2 < 0 || d2 < best_d2) {  // roads ascend by id, chain indices ascend: the first of equals
                best_d2 = d2;
                best_road = r.id;
                best_to = c - at;
                if (d2 == 0) {
                    const std::size_t other = i > 0 ? i - 1U : (r.cells.size() > 1U ? 1U : 0U);
                    best_to = cell_centre(r.cells[other], n) - at;
                }
            }
        }
    }
    int d = 0;
    if (best_d2 >= 0) {
        row_.road = best_road;
        d = structure_card(best_to);
    } else {
        row_.road = 0;
        d = downhill(at);
    }
    // 3. the threshold
    const auto passes = [&](int k) {
        const PlanVec v = structure_cardinal(k);
        const PlanVec p{at.x + t.threshold_m * v.x, at.y + t.threshold_m * v.y};
        return w_.in_map(p) && !w_.wet(p);
    };
    if (!passes(d)) {
        bool ok = false;
        for (int k = 1; k <= 3 && !ok; ++k) {
            if (passes((d + k) % 4)) {
                d = (d + k) % 4;
                ok = true;
            }
        }
        if (!ok) {
            ++w_.counters.threshold_wet;
        }
    }
    facing_ = d;
    const int top = static_cast<int>(k_.k.top);
    row_.entry = k_.k.yard > 0 ? ENTRY_DOOR : (top == 0 ? ENTRY_MOUTH : ENTRY_STAIR);
}

// 10
void Maker::entrance_hold() {
    const PlanInfo& plan = *p_.plan;
    o_ = plan.o;
    row_.anchor_x = plan.row->anchor_x;
    row_.anchor_y = plan.row->anchor_y;
    row_.plan = plan.row->id;
    row_.part = 0;
    en_ = plan.c;
    facing_ = downhill(o_ + en_);
    row_.road = 0;
    row_.entry = ENTRY_GATE;
}

// 7.5: the footprint [0, wf) x [-(wr div 2), ...) stands on dry ground.
bool Maker::grounded(std::int64_t wf, std::int64_t wr) const noexcept {
    const std::int64_t r0 = -(wr / 2), r1 = r0 + wr;
    const std::array<PlanVec, 5> pts = {map_of(0, 2 * r0), map_of(2 * wf, 2 * r0), map_of(2 * wf, 2 * r1),
                                        map_of(0, 2 * r1), map_of(wf, r0 + r1)};
    const bool reserved = w_.in_footprint(o_, 0);
    for (const PlanVec& p : pts) {
        if (!w_.in_map(p) || w_.wet(p)) {
            return false;
        }
        if (reserved) {
            // 7.5: inside the anchor cell's own 16 m square, the metres 16 a to
            // 16 a + 15 (integration ruling L-17).
            if (p.x < o_.x - 8 || p.x >= o_.x + 8 || p.y < o_.y - 8 || p.y >= o_.y + 8) {
                return false;
            }
        } else if (w_.in_footprint(p, 0)) {
            return false;
        }
    }
    return true;
}

// 9.6 step 1: the mouth in plan units.
PlanVec Maker::burrow_mouth(int d) {
    const StructuresTuning& t = w_.in.tuning;
    const std::int64_t own = p_.hold ? p_.owner : w_.site(p_.owner)->settlement;
    const PlanVec at = o_ + en_;
    for (std::int64_t ring = t.burrow_mouth_min; ring <= t.burrow_mouth_max; ++ring) {
        for (std::int64_t j = -ring; j <= ring; ++j) {
            for (std::int64_t i = -ring; i <= ring; ++i) {
                if (std::max(i < 0 ? -i : i, j < 0 ? -j : j) != ring) {
                    continue;
                }
                const PlanVec p{at.x + 2 * i, at.y + 2 * j};
                if (w_.in_map(p) && !w_.wet(p) && !w_.in_footprint(p, own)) {
                    return p - o_;
                }
            }
        }
    }
    ++w_.counters.burrow_unplaced;
    const PlanVec v = structure_cardinal(d);
    return PlanVec{en_.x + t.threshold_m * v.x, en_.y + t.threshold_m * v.y};
}

}  // namespace worldgen::derive::structures_detail
