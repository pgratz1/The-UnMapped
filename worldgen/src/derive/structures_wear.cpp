// P6-09 12.3: wear. Rooms collapse from the leaves of the tree inward, never a
// kept room; passages cave in; storeys lost leave the floor below open.

#include <cstdint>
#include <vector>

#include "structures_internal.hpp"

namespace worldgen::derive::structures_detail {

void Maker::wear() {
    const int d = p_.decay;
    if (d < 2 || rooms_.empty()) {
        return;
    }
    const StructuresTuning& t = w_.in.tuning;
    const std::int64_t collapse = d == 2 ? t.collapse_2 : (d == 3 ? t.collapse_3 : t.collapse_4);
    const std::int64_t damage = d == 2 ? t.damage_2 : (d == 3 ? t.damage_3 : t.damage_4);
    const std::int64_t cavein = d == 2 ? t.cavein_2 : (d == 3 ? t.cavein_3 : t.cavein_4);
    const std::size_t n = rooms_.size();
    // A hold's plan rooms and room 1 never collapse. P6-09d H6: with
    // hold_wear 1 they may still be damaged (step 6); with 0 they are never
    // touched, as built. H9 (hold_wear 2 in a rich hold): a plan dwelling row
    // or plan gallery may collapse by the step's own rule; room 1 and the
    // plan halls never do.
    const bool wear2 = p_.hold && t.hold_wear == 2 && t.hold_rich == 1;
    const auto fixed = [this, wear2](std::size_t seq) {
        if (!p_.hold) {
            return false;
        }
        const Room& r = rooms_[seq - 1U];
        if (seq == 1U || r.part <= 0) {
            return seq == 1U;
        }
        return !(wear2 && (r.role == ROOM_QUARTER || r.role == ROOM_GALLERY));
    };
    const auto plan_room = [this](std::size_t seq) {
        return p_.hold && (seq == 1U || rooms_[seq - 1U].part > 0);
    };
    const bool hold_wear = t.hold_wear >= 1;
    const auto undamaged = [&plan_room, hold_wear](std::size_t seq) { return !hold_wear && plan_room(seq); };
    std::vector<char> kept(n + 1U, 0), kept_below(n + 1U, 0), collapsed(n + 1U, 0);
    kept[1] = 1;
    for (const db::StructureItemTableRow& item : items_) {
        for (int r = static_cast<int>(item.room); r != 0 && kept[static_cast<std::size_t>(r)] == 0;
             r = room(r).parent) {
            kept[static_cast<std::size_t>(r)] = 1;
        }
        // a path that reaches a kept room is kept from there on
    }
    for (const db::StructureItemTableRow& item : items_) {  // the paths above stop early: finish them
        for (int r = static_cast<int>(item.room); r != 0; r = room(r).parent) {
            kept[static_cast<std::size_t>(r)] = 1;
        }
    }
    // 1. collapse (tree children have larger seqs)
    std::vector<char> open_child(n + 1U, 0);
    for (std::size_t seq = n; seq >= 1U; --seq) {
        const Room& r = rooms_[seq - 1U];
        if (kept[seq] != 0) {
            kept_below[seq] = 1;
        }
        if (kept[seq] == 0 && open_child[seq] == 0 && !fixed(seq) &&
            permille(dw(1, static_cast<std::int64_t>(seq), 1), collapse)) {
            collapsed[seq] = 1;
        }
        if (r.parent != 0) {
            const auto p = static_cast<std::size_t>(r.parent);
            if (collapsed[seq] == 0) {
                open_child[p] = 1;
            }
            if (kept_below[seq] != 0) {
                kept_below[p] = 1;
            }
        }
    }
    // 2. cave-ins. H9: also the plan tunnel from room 1 to a gallery cluster.
    const auto may_cave = [&](const Link& l) {
        if (l.tree == 0) {
            return false;
        }
        const bool takes = l.kind == LINK_PASSAGE ||
                           (wear2 && l.kind == LINK_TUNNEL && room(l.tree).role == ROOM_GALLERY);
        const auto far = static_cast<std::size_t>(l.tree);
        return takes && collapsed[far] == 0 && kept_below[far] == 0;
    };
    if (k_.k.family == FAMILY_MINE || k_.k.family == FAMILY_HOLD) {
        for (std::size_t i = 0; i < links_.size(); ++i) {
            Link& l = links_[i];
            if (may_cave(l) && permille(dw(1, static_cast<std::int64_t>(i) + 1, 3), cavein)) {
                l.state = LINK_COLLAPSED;
            }
        }
    }
    // 3. loops
    for (std::size_t i = 0; i < links_.size(); ++i) {
        if (links_[i].loop && permille(dw(1, static_cast<std::int64_t>(i) + 1, 0), collapse)) {
            links_[i].state = LINK_COLLAPSED;
        }
    }
    // 4.
    for (Link& l : links_) {
        if ((l.a != 0 && collapsed[static_cast<std::size_t>(l.a)] != 0) ||
            (l.b != 0 && collapsed[static_cast<std::size_t>(l.b)] != 0)) {
            l.state = LINK_COLLAPSED;
        }
    }
    // 5. open to the sky
    std::vector<char> open(n + 1U, 0);
    if (p_.n_lost > 0) {
        const Level* top = nullptr;
        for (const Level& l : levels_) {
            if (l.kind == LEVEL_STOREY && (top == nullptr || l.index > top->index)) {
                top = &l;
            }
        }
        if (top != nullptr) {
            for (const int s : top->rooms) {
                open[static_cast<std::size_t>(s)] = 1;
            }
        } else if (const Level* ground = level_at(0)) {
            for (const int s : ground->rooms) {
                const PlanVec m = middle(room(s));
                if (m.x >= 2 * core_.f0 && m.x <= 2 * core_.f1 && m.y >= 2 * core_.r0 && m.y <= 2 * core_.r1) {
                    open[static_cast<std::size_t>(s)] = 1;
                }
            }
        }
    }
    // 6. damage
    for (std::size_t seq = 1; seq <= n; ++seq) {
        Room& r = rooms_[seq - 1U];
        if (collapsed[seq] != 0) {
            r.state = ROOM_COLLAPSED;
        } else if (open[seq] != 0) {
            r.state = ROOM_OPEN;
        } else if (!undamaged(seq) && permille(dw(1, static_cast<std::int64_t>(seq), 2), damage)) {
            r.state = ROOM_DAMAGED;
        }
    }
    // P6-09d 9.1 step 3: the floor, with no draw. A break where none came by
    // chance, and a damaged great hall where no room is damaged.
    if (wear2) {
        bool acted = false;
        bool broken = false;
        for (std::size_t seq = 1; seq <= n; ++seq) {
            broken = broken || collapsed[seq] != 0;
        }
        for (const Link& l : links_) {
            broken = broken || (l.tree != 0 && l.state == LINK_COLLAPSED);
        }
        if (!broken) {
            std::vector<char> child(n + 1U, 0);
            for (std::size_t seq = 1; seq <= n; ++seq) {
                if (rooms_[seq - 1U].parent != 0) {
                    child[static_cast<std::size_t>(rooms_[seq - 1U].parent)] = 1;
                }
            }
            std::size_t pick = 0;
            for (std::size_t seq = n; seq >= 2U && pick == 0; --seq) {
                if (kept[seq] == 0 && !fixed(seq) && child[seq] == 0) {
                    pick = seq;
                }
            }
            if (pick != 0) {
                collapsed[pick] = 1;
                rooms_[pick - 1U].state = ROOM_COLLAPSED;
                for (Link& l : links_) {
                    if (l.a == static_cast<int>(pick) || l.b == static_cast<int>(pick)) {
                        l.state = LINK_COLLAPSED;
                    }
                }
                acted = true;
            } else if (k_.k.family == FAMILY_HOLD) {
                for (std::size_t i = links_.size(); i >= 1U; --i) {
                    if (may_cave(links_[i - 1U])) {
                        links_[i - 1U].state = LINK_COLLAPSED;
                        acted = true;
                        break;
                    }
                }
            }
        }
        bool damaged = false;
        for (const Room& r : rooms_) {
            damaged = damaged || r.state == ROOM_DAMAGED;
        }
        if (!damaged && great_hall_ != 0 && room(great_hall_).state == ROOM_INTACT) {
            room(great_hall_).state = ROOM_DAMAGED;
            acted = true;
        }
        if (acted) {
            ++w_.counters.hold_wear_floor;
        }
    }
}

}  // namespace worldgen::derive::structures_detail
