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
    // touched, as built.
    const auto fixed = [this](std::size_t seq) {
        return p_.hold && (seq == 1U || rooms_[seq - 1U].part > 0);
    };
    const bool hold_wear = t.hold_wear == 1;
    const auto undamaged = [&fixed, hold_wear](std::size_t seq) { return !hold_wear && fixed(seq); };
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
    // 2. cave-ins
    if (k_.k.family == FAMILY_MINE || k_.k.family == FAMILY_HOLD) {
        for (std::size_t i = 0; i < links_.size(); ++i) {
            Link& l = links_[i];
            if (l.kind != LINK_PASSAGE || l.tree == 0) {
                continue;
            }
            const auto far = static_cast<std::size_t>(l.tree);
            if (collapsed[far] == 0 && kept_below[far] == 0 &&
                permille(dw(1, static_cast<std::int64_t>(i) + 1, 3), cavein)) {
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
}

}  // namespace worldgen::derive::structures_detail
