// P6-09 9.6: dug ways. A digger that holds a place has dug its own way in,
// past the lock of its vault, between neighbouring rooms and, in a town, into
// the structure next door. Burrows come last among a structure's links.

#include <algorithm>
#include <cstdint>
#include <optional>
#include <tuple>
#include <vector>

#include "structures_internal.hpp"

namespace worldgen::derive::structures_detail {

bool Maker::closed(const Room& r) const noexcept {
    if (r.state == ROOM_COLLAPSED || r.part > 0 || r.role == ROOM_VAULT) {
        return true;
    }
    if (r.far) {
        const auto seq = static_cast<std::size_t>(&r - rooms_.data()) + 1U;
        const int link = seq < tree_.size() ? tree_[seq] : 0;
        return link != 0 && links_[static_cast<std::size_t>(link) - 1U].state == LINK_SEALED;
    }
    return false;
}

void Maker::burrows() {
    if (!p_.dug || digger_room_ == 0) {
        return;
    }
    const StructuresTuning& t = w_.in.tuning;
    const int r0 = digger_room_;
    const int l0 = room(r0).level;
    burrow_level = l0;
    burrow_ready = true;
    int n = 0;
    const auto burrow = [this, &n](int level, int to_level, int a, int b) -> Link& {
        ++n;
        Link& link = add_link(LINK_BURROW, LINK_OPEN, level, to_level, a, b, {3, n, 0, 0});
        link.width = 1;
        link.burrow = n;
        return link;
    };
    // 1. the way in
    if (p_.door_sealed && !room(r0).boxed) {
        const PlanVec mouth = burrow_mouth(facing_);
        const PlanVec mid = middle(room(r0));
        Link& link = burrow(base_, l0, 0, r0);
        link.pts.push_back(mouth);
        link.pts.push_back(plan_of(mid.x, mid.y));
    }
    // 2. the vault
    for (std::size_t i = 0; i < links_.size(); ++i) {
        if (links_[i].a == r0 && links_[i].state == LINK_LOCKED && links_[i].tree != 0) {
            if (permille(dr(2, 0, 1), t.burrow_vault_permille)) {
                const int vault = links_[i].tree;
                const std::vector<PlanVec> pts = links_[i].pts;
                Link& link = burrow(l0, l0, r0, vault);
                link.pts = pts;
            }
            break;
        }
    }
    // 3. joins
    Level* level = level_at(l0);
    if (level == nullptr || t.burrow_joins <= 0) {
        return;
    }
    struct Cand {
        std::int64_t gamma = 0;
        int p = 0, c = 0, sigma = 0;
        std::int64_t m = 0;
        std::optional<Rect> band;
    };
    std::vector<Cand> cands;
    const auto linked = [this](int a, int b) {
        for (const Link& k : links_) {
            if ((k.a == a && k.b == b) || (k.a == b && k.b == a)) {
                return true;
            }
        }
        return false;
    };
    const auto clear = [this, level](const Rect& band) {
        for (const int s : level->rooms) {
            if (overlap(band, room(s).r)) {
                return false;
            }
        }
        for (const Rect& r : level->corridors) {
            if (overlap(band, r)) {
                return false;
            }
        }
        for (const Rect& r : level->bands) {
            if (overlap(band, r)) {
                return false;
            }
        }
        return true;
    };
    for (std::size_t i = 0; i < level->rooms.size(); ++i) {
        for (std::size_t j = i + 1; j < level->rooms.size(); ++j) {
            const int ps = std::min(level->rooms[i], level->rooms[j]);
            const int cs = std::max(level->rooms[i], level->rooms[j]);
            const Room& p = room(ps);
            const Room& c = room(cs);
            if (p.boxed || c.boxed || closed(p) || closed(c) || linked(ps, cs)) {
                continue;
            }
            const std::int64_t rl = std::max(p.r.r0, c.r.r0), rh = std::min(p.r.r1, c.r.r1);
            const std::int64_t fl = std::max(p.r.f0, c.r.f0), fh = std::min(p.r.f1, c.r.f1);
            Cand k;
            k.p = ps;
            k.c = cs;
            bool found = false;
            if (rh - rl >= 1) {
                k.m = plan_div(rl + rh - 1, 2);
                if (c.r.f0 >= p.r.f1) {
                    k.sigma = 0;
                    k.gamma = c.r.f0 - p.r.f1;
                    k.band = Rect{p.r.f1, k.m, c.r.f0, k.m + 1};
                    found = true;
                } else if (p.r.f0 >= c.r.f1) {
                    k.sigma = 2;
                    k.gamma = p.r.f0 - c.r.f1;
                    k.band = Rect{c.r.f1, k.m, p.r.f0, k.m + 1};
                    found = true;
                }
            } else if (fh - fl >= 1) {
                k.m = plan_div(fl + fh - 1, 2);
                if (c.r.r0 >= p.r.r1) {
                    k.sigma = 1;
                    k.gamma = c.r.r0 - p.r.r1;
                    k.band = Rect{k.m, p.r.r1, k.m + 1, c.r.r0};
                    found = true;
                } else if (p.r.r0 >= c.r.r1) {
                    k.sigma = 3;
                    k.gamma = p.r.r0 - c.r.r1;
                    k.band = Rect{k.m, c.r.r1, k.m + 1, p.r.r0};
                    found = true;
                }
            }
            if (!found || k.gamma > t.burrow_reach) {
                continue;
            }
            if (k.gamma == 0) {
                k.band.reset();
            } else if (!clear(*k.band)) {
                continue;
            }
            cands.push_back(k);
        }
    }
    std::stable_sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) {
        return std::make_tuple(a.gamma, a.p, a.c) < std::make_tuple(b.gamma, b.p, b.c);
    });
    std::int64_t laid = 0;
    for (const Cand& k : cands) {
        if (laid >= t.burrow_joins) {
            break;
        }
        if (k.band && !clear(*k.band)) {
            continue;
        }
        const Rect pr = room(k.p).r, cr = room(k.c).r;
        const auto wall = [](const Rect& r, int sigma, std::int64_t m) {
            switch (sigma) {
                case 0: return PlanVec{2 * r.f1, 2 * m + 1};
                case 2: return PlanVec{2 * r.f0, 2 * m + 1};
                case 1: return PlanVec{2 * m + 1, 2 * r.r1};
                default: return PlanVec{2 * m + 1, 2 * r.r0};
            }
        };
        Link& link = burrow(l0, l0, k.p, k.c);
        const PlanVec a = wall(pr, k.sigma, k.m);
        link.pts.push_back(plan_of(a.x, a.y));
        if (k.gamma > 0) {
            const std::int64_t q = structure_winding_spacing(k.gamma);
            const PlanVec dir = k.sigma == 0   ? PlanVec{1, 0}
                                : k.sigma == 2 ? PlanVec{-1, 0}
                                : k.sigma == 1 ? PlanVec{0, 1}
                                               : PlanVec{0, -1};
            for (std::int64_t j = 1; j <= structure_winding_points(k.gamma); ++j) {
                const std::int64_t lateral = 2 * k.m + 1 + pick_i(dr(2, 64 * n + j, 0), 3) - 1;
                const std::int64_t along = 2 * q * j;
                const PlanVec at = dir.x != 0 ? PlanVec{a.x + dir.x * along, lateral}
                                              : PlanVec{lateral, a.y + dir.y * along};
                link.pts.push_back(plan_of(at.x, at.y));
            }
            const PlanVec z = wall(cr, (k.sigma + 2) % 4, k.m);
            link.pts.push_back(plan_of(z.x, z.y));
            level->bands.push_back(*k.band);
        }
        ++laid;
    }
}

// 9.6 step 4
void cross_burrows(World& world, std::vector<StructureResult>& made, std::span<const int> burrow_levels) {
    const StructuresTuning& t = world.in.tuning;
    if (t.burrow_cross != 1) {
        return;
    }
    struct Box {
        std::int64_t u0, v0, u1, v1;
    };
    const auto box = [](const db::StructureRoomTableRow& r) { return Box{r.u0, r.v0, r.u1, r.v1}; };
    const auto hits = [](const Box& a, const Box& b) {
        return a.u0 < b.u1 && b.u0 < a.u1 && a.v0 < b.v1 && b.v0 < a.v1;
    };
    for (const Pre& pa : world.pre) {
        StructureResult& a = made[static_cast<std::size_t>(pa.id) - 1U];
        const int l0 = burrow_levels[static_cast<std::size_t>(pa.id) - 1U];
        if (pa.hold || !pa.dug || l0 == 1000 || a.row.plan <= 0) {
            continue;
        }
        const db::StructureLevelTableRow* la = level_row(a, l0);
        if (la == nullptr) {
            continue;
        }
        for (const Pre& pb : world.pre) {
            if (pb.hold || pb.id == pa.id || pb.kit.k.burrows != 1) {
                continue;
            }
            const StructureResult& b = made[static_cast<std::size_t>(pb.id) - 1U];
            if (b.row.plan != a.row.plan) {
                continue;
            }
            bool have = false;
            std::tuple<std::int64_t, std::int64_t, std::int64_t> best{};
            std::array<PlanVec, 2> best_pts{};
            std::int64_t best_level = 0;
            for (const db::StructureRoomTableRow& ra : a.rooms) {
                if (ra.level != l0 || closed_to_burrows(a, static_cast<int>(ra.seq))) {
                    continue;
                }
                for (const db::StructureRoomTableRow& rb : b.rooms) {
                    const db::StructureLevelTableRow* lb = level_row(b, rb.level);
                    if (lb == nullptr || lb->floor_dm != la->floor_dm ||
                        closed_to_burrows(b, static_cast<int>(rb.seq))) {
                        continue;
                    }
                    const Box x = box(ra), y = box(rb);
                    Box band{};
                    std::array<PlanVec, 2> pts{};
                    std::int64_t gap = -1;
                    const std::int64_t vl = std::max(x.v0, y.v0), vh = std::min(x.v1, y.v1);
                    const std::int64_t ul = std::max(x.u0, y.u0), uh = std::min(x.u1, y.u1);
                    if (vh - vl >= 2 && (y.u0 >= x.u1 || x.u0 >= y.u1)) {
                        const std::int64_t lo = std::min(x.u1, y.u1), hi = std::max(x.u0, y.u0);
                        const std::int64_t c = plan_div(vl + vh, 2);
                        gap = hi - lo;
                        band = Box{lo, c - 1, hi, c + 1};
                        pts = y.u0 >= x.u1 ? std::array<PlanVec, 2>{PlanVec{lo, c}, PlanVec{hi, c}}
                                           : std::array<PlanVec, 2>{PlanVec{hi, c}, PlanVec{lo, c}};
                    } else if (uh - ul >= 2 && (y.v0 >= x.v1 || x.v0 >= y.v1)) {
                        const std::int64_t lo = std::min(x.v1, y.v1), hi = std::max(x.v0, y.v0);
                        const std::int64_t c = plan_div(ul + uh, 2);
                        gap = hi - lo;
                        band = Box{c - 1, lo, c + 1, hi};
                        pts = y.v0 >= x.v1 ? std::array<PlanVec, 2>{PlanVec{c, lo}, PlanVec{c, hi}}
                                           : std::array<PlanVec, 2>{PlanVec{c, hi}, PlanVec{c, lo}};
                    }
                    if (gap < 2 || gap > 2 * t.burrow_reach) {
                        continue;
                    }
                    bool blocked = false;
                    for (const db::StructureRoomTableRow& r : a.rooms) {
                        blocked = blocked || (r.level == l0 && r.part == 0 && hits(band, box(r)));
                    }
                    for (const db::StructureRoomTableRow& r : b.rooms) {
                        blocked = blocked || (r.level == rb.level && r.part == 0 && hits(band, box(r)));
                    }
                    if (blocked) {
                        continue;
                    }
                    const auto k = std::make_tuple(gap, ra.seq, rb.seq);
                    if (!have || k < best) {
                        have = true;
                        best = k;
                        best_pts = pts;
                        best_level = rb.level;
                    }
                }
            }
            if (!have) {
                continue;
            }
            db::StructureLinkTableRow link;
            link.structure = pa.id;
            link.seq = static_cast<std::int64_t>(a.links.size()) + 1;
            link.kind = LINK_BURROW;
            link.state = LINK_OPEN;
            link.level = l0;
            link.to_level = best_level;
            link.a = std::get<1>(best);
            link.b = 0;
            link.to_structure = pb.id;
            link.to_room = std::get<2>(best);
            link.width = 1;
            link.points = encode_plan_points(best_pts);
            a.links.push_back(std::move(link));
            break;
        }
    }
}

}  // namespace worldgen::derive::structures_detail
