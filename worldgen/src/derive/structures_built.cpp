// P6-09 7.5, 9.1 (built floors), 9.2: family 1, floors of rooms. The footprint
// is divided, leaves are reached breadth first by doors, and one stair cell
// lines up through the storeys.

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

#include "structures_internal.hpp"

namespace worldgen::derive::structures_detail {

namespace {

bool holds_step(const Rect& r, std::int64_t f, std::int64_t s) noexcept {
    return f >= r.f0 && f < r.f1 && s >= r.r0 && s < r.r1;
}

bool neighbours(const Rect& a, const Rect& b) noexcept {
    const std::int64_t rl = std::max(a.r0, b.r0), rh = std::min(a.r1, b.r1);
    const std::int64_t fl = std::max(a.f0, b.f0), fh = std::min(a.f1, b.f1);
    return ((a.f1 == b.f0 || b.f1 == a.f0) && rh - rl >= 1) || ((a.r1 == b.r0 || b.r1 == a.r0) && fh - fl >= 1);
}

}  // namespace

void Maker::built_footprint() {
    const StructureKit& k = k_.k;
    std::int64_t wf = 0, wr = 0;
    if (p_.great) {
        wf = wr = k_.sc(k.span_max + w_.in.tuning.great_add);
        if (k.yard > 0) {
            wf = wr = std::min(wf, k_.sc(k.yard));
        }
    } else {
        const std::int64_t n = std::max<std::int64_t>(1, k.span_max - k.span_min + 1);
        wf = k_.sc(k.span_min + pick_i(ds(1, 0), n));
        wr = k_.sc(k.span_min + pick_i(ds(1, 1), n));
    }
    wf = std::max<std::int64_t>(2, wf);
    wr = std::max<std::int64_t>(2, wr);
    if (top_ == 0 && k.yard > 0) {
        bool found = false;
        for (std::int64_t j = 0; !found; ++j) {
            const std::int64_t a = std::max<std::int64_t>(2, wf - j), b = std::max<std::int64_t>(2, wr - j);
            if (grounded(a, b)) {
                wf = a;
                wr = b;
                found = true;
            } else if (a == 2 && b == 2) {
                break;
            }
        }
        if (!found) {
            wf = wr = 2;
            ++w_.counters.ground_relaxed;
        }
    }
    footprint_ = Rect{0, -(wr / 2), wf, -(wr / 2) + wr};
    core_ = footprint_;
    if (k.core == 2) {
        core_.f0 = wf - (wf + 1) / 2;
    }
    if (k.core > 0) {
        stair_f_ = core_.f0 + pick_i(ds(0, 2), core_.wf());
        stair_r_ = core_.r0 + pick_i(ds(0, 3), core_.wr());
        if (stair_f_ == 0 && stair_r_ == 0) {
            stair_f_ = 1;
        }
    }
}

// One floor: divide, reach, give the roles of 9.1 to leaves.
void Maker::built_level(Level& l, const Rect& floor, std::int64_t ef, std::int64_t er, std::span<const Spec> specs) {
    const StructuresTuning& t = w_.in.tuning;
    StructureSplitRule rule;
    rule.room_min = k_.sc(k_.k.room_min);
    rule.room_max = std::max(rule.room_min, k_.sc(k_.k.room_max));
    rule.split_permille = t.split_permille;
    rule.split_depth = t.split_depth;
    const std::int64_t base = 4096 * lambda(l.index);
    std::vector<Rect> leaves;
    structure_split_into(floor, 1, 0, rule, [&](std::int64_t node, std::int64_t k) { return ds(base + node, k); },
                         leaves);
    const Spec* spec = specs.empty() ? nullptr : &specs.front();
    leaves = structure_split_sorted(std::move(leaves), spec != nullptr && spec->unit, floor);
    std::size_t entry = 0;
    for (std::size_t i = 0; i < leaves.size(); ++i) {
        if (holds_step(leaves[i], ef, er)) {
            entry = i;
            break;
        }
    }
    std::vector<int> seq_of(leaves.size(), 0);
    std::vector<std::size_t> queue{entry};
    seq_of[entry] = add_room(l, static_cast<int>(entry), leaves[entry], ROOM_ENTRY, false, 0);
    l.entry = seq_of[entry];
    for (std::size_t head = 0; head < queue.size(); ++head) {
        const std::size_t a = queue[head];
        for (std::size_t b = 0; b < leaves.size(); ++b) {
            if (seq_of[b] != 0 || !neighbours(leaves[a], leaves[b])) {
                continue;
            }
            seq_of[b] = add_room(l, static_cast<int>(b), leaves[b], ROOM_CHAMBER, false, seq_of[a]);
            door_between(l, seq_of[a], seq_of[b], LINK_OPEN, false);
            queue.push_back(b);
        }
    }
    l.next_i = static_cast<int>(leaves.size());
    int far = 0;
    for (const int s : l.rooms) {
        const Room& c = room(s);
        if (far == 0) {
            far = s;
            continue;
        }
        const Room& b = room(far);
        if (c.depth > b.depth || (c.depth == b.depth && (c.r.f1 > b.r.f1 || (c.r.f1 == b.r.f1 && c.idx < b.idx)))) {
            far = s;
        }
    }
    l.far_leaf = far;
    if (spec == nullptr) {
        return;
    }
    const int guard = spec->unit && room(far).parent != 0 && room(room(far).parent).level == l.index
                          ? room(far).parent
                          : far;
    if (guard != far) {
        room(guard).role = spec->role;
        room(guard).special = true;
        room(far).role = spec->far_role;
        room(far).special = true;
        room(far).far = true;
        for (Link& k : links_) {
            if (k.tree == far) {
                k.state = spec->door;
            }
        }
        note_special(*spec, guard, far);
    } else {
        room(far).role = spec->role;
        room(far).special = true;
        note_special(*spec, far, 0);
        if (spec->unit) {  // a floor of one leaf: the guard room holds what the far room would
            SiteRooms& sr = rooms_of(spec->owner);
            if (spec->far_role == ROOM_VAULT) {
                sr.vault = far;
            } else {
                sr.horror = far;
            }
        }
    }
}

// The storeys and the cellar, and the stairs of the stair cell (7.5).
void Maker::built_storeys() {
    if (k_.k.core <= 0 || top_ != 0) {
        return;
    }
    const auto stair_room = [this](const Level& l) {
        for (const int s : l.rooms) {
            if (holds_step(room(s).r, stair_f_, stair_r_)) {
                return s;
            }
        }
        return l.entry;
    };
    const int kept = p_.n_up - p_.n_lost;
    for (int k = 1; k <= kept; ++k) {
        Level& l = add_level(k, 0, LEVEL_STOREY, FAMILY_BUILT, 0, false);
        built_level(l, core_, stair_f_, stair_r_, {});
        loops(l);
    }
    const bool cellar = k_.k.cellar == 1 && w_.dungeon(p_.owner) == nullptr && level_at(-1) == nullptr;
    if (cellar) {
        Level& l = add_level(-1, 0, LEVEL_CELLAR, FAMILY_BUILT, 0, false);
        built_level(l, core_, stair_f_, stair_r_, {});
        loops(l);
    }
    const int kind = k_.descent == 1 ? LINK_STAIR : (k_.descent == 2 ? LINK_SHAFT : LINK_RAMP);
    for (int low = cellar ? -1 : 0; low < kept; ++low) {
        Level* lower = level_at(low);
        Level* upper = level_at(low + 1);
        if (lower == nullptr || upper == nullptr) {
            continue;
        }
        const int a = stair_room(*upper), b = stair_room(*lower);
        lower->stair_room = b;
        upper->stair_room = a;
        Link& link = add_link(kind, LINK_OPEN, low + 1, low, a, b, {2, low + 64, 0, 0});
        link.tree = low < 0 ? b : a;  // the floor farther from the ground hangs on the nearer
        if (low < 0) {
            room(b).parent = a;
        } else {
            room(a).parent = b;
        }
        link.pts.push_back(plan_of(2 * stair_f_ + 1, 2 * stair_r_ + 1));
    }
}

// 9.2: the rooms a type names.
void Maker::built_roles() {
    Level* first = nullptr;
    Level* top = nullptr;
    for (Level& l : levels_) {
        if (l.ordinal == 1) {
            first = &l;
        }
        if (l.kind == LEVEL_STOREY && (top == nullptr || l.index > top->index)) {
            top = &l;
        }
    }
    if (top != nullptr) {
        book_leaf_ = top->far_leaf;
    }
    if (first == nullptr) {
        return;
    }
    const auto block = [this, first](int role) {
        int best = 0;
        std::int64_t best_area = 0;
        for (const int s : first->rooms) {
            const Room& c = room(s);
            const PlanVec m = middle(c);
            if (c.special || m.x < 2 * core_.f0 || m.x > 2 * core_.f1 || m.y < 2 * core_.r0 || m.y > 2 * core_.r1) {
                continue;
            }
            const std::int64_t area = c.r.wf() * c.r.wr();
            if (best == 0 || area > best_area ||
                (area == best_area &&
                 (c.r.f1 > room(best).r.f1 || (c.r.f1 == room(best).r.f1 && c.idx < room(best).idx)))) {
                best = s;
                best_area = area;
            }
        }
        if (best != 0) {
            room(best).role = role;
        }
        return best;
    };
    if (p_.type == ST_SHRINE) {
        if (first->far_leaf != 0 && !room(first->far_leaf).special) {
            room(first->far_leaf).role = ROOM_ALTAR;
            altar_ = first->far_leaf;
        }
    } else if (p_.type == ST_TEMPLE) {
        sanctuary_ = block(ROOM_ALTAR);
    } else if (p_.type == ST_SEAT) {
        keep_ = block(ROOM_KEEP);
    }
}

}  // namespace worldgen::derive::structures_detail
