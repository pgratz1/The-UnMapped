// P6-09 9.4, 11: the heart and the items: what sits in which room.

#include <algorithm>
#include <cstdint>
#include <vector>

#include "structures_internal.hpp"
#include "worldgen/derive/sites.hpp"

namespace worldgen::derive::structures_detail {

// 9.4
int Maker::heart() const {
    if (p_.hold) {
        return great_hall_ != 0 ? great_hall_ : 1;
    }
    for (const std::int64_t x : p_.covered) {
        for (const SiteRooms& s : site_rooms_) {
            if (s.site == x && (s.inhabitant != 0 || s.burial != 0)) {
                return s.inhabitant != 0 ? s.inhabitant : s.burial;
            }
        }
    }
    if (book_leaf_ != 0) {
        return book_leaf_;
    }
    for (const int r : {keep_, sanctuary_, altar_}) {
        if (r != 0) {
            return r;
        }
    }
    const Level* last = nullptr;
    for (const Level& l : levels_) {
        if (l.ordinal > 0 && (last == nullptr || l.ordinal > last->ordinal)) {
            last = &l;
        }
    }
    int best = 1;
    if (last != nullptr) {
        best = 0;
        for (const int s : last->rooms) {
            const Room& c = room(s);
            if (best == 0 || c.r.f1 > room(best).r.f1 || (c.r.f1 == room(best).r.f1 && c.idx < room(best).idx)) {
                best = s;
            }
        }
    }
    return best == 0 ? 1 : best;
}

void Maker::items() {
    if (rooms_.empty()) {
        return;
    }
    const int h = heart();
    const auto put = [this](int room_seq, int kind, std::int64_t ref) {
        db::StructureItemTableRow r;
        r.structure = p_.id;
        r.seq = static_cast<std::int64_t>(items_.size()) + 1;
        r.room = room_seq;
        r.kind = kind;
        r.ref = ref;
        items_.push_back(r);
    };
    const SiteRooms none{};
    const auto rooms_for = [this, &none](std::int64_t site) -> const SiteRooms& {
        for (const SiteRooms& s : site_rooms_) {
            if (s.site == site) {
                return s;
            }
        }
        return none;
    };
    const SiteRooms& own = rooms_for(0);  // a hold's gate unit
    if (p_.hold) {
        const std::int64_t seal = w_.warren_depth(p_.owner) > 0 ? w_.warren_seal(p_.owner) : 0;
        if (seal != 0) {
            put(own.gate != 0 ? own.gate : h, ITEM_SEAL, seal);
        }
    }
    bool book_here = false;
    for (const std::int64_t x : p_.covered) {
        const SiteRooms& sr = rooms_for(x);
        const SiteFact* f = w_.site(x);
        const db::DungeonTableRow* d = w_.dungeon(x);
        const Occupant q = w_.occupant(x);
        // kinds 1 and 2
        bool in_horror = false;
        if (q.type != 0) {
            int at = 0;
            if (p_.hold) {
                in_horror = own.horror != 0 && (q.type == 2 || q.type == 3);
                at = in_horror ? own.horror : great_hall_;
            } else if (q.type == 3 && sr.horror != 0) {
                at = sr.horror;
            } else {
                at = sr.inhabitant != 0 ? sr.inhabitant : (sr.burial != 0 ? sr.burial : sr.horror);
            }
            if (at == 0) {
                at = h;
            }
            put(at, q.type == 8 ? ITEM_CREATURE : ITEM_INHABITANT, q.type == 8 ? q.id : x);
            if (x == p_.digger_site) {
                digger_room_ = at;
            }
        }
        // kind 3
        for (const db::DungeonPrizeRow& prize : w_.in.prizes) {
            if (prize.site != x) {
                continue;
            }
            int at = 0;
            if (p_.hold) {
                // P6-09d 9.2 item 3: the strongroom takes the prizes of the halls
                at = in_horror ? own.horror
                               : (strongroom_ != 0 ? strongroom_ : (seat_hall_ != 0 ? seat_hall_ : great_hall_));
            } else {
                at = sr.vault != 0 ? sr.vault : sr.horror;
            }
            put(at != 0 ? at : h, ITEM_PRIZE, prize.id);
        }
        // kind 4
        for (const db::SpellbookTableRow& b : w_.in.spellbooks) {
            if (b.site != x) {
                continue;
            }
            int at = h;
            if (!p_.hold) {
                if (b.place == 2) {
                    at = sr.vault != 0 ? sr.vault : (sr.burial != 0 ? sr.burial : h);
                } else if (p_.type == ST_TOWER && book_leaf_ != 0) {
                    at = book_leaf_;
                }
            }
            book_here = book_here || at == book_leaf_;
            put(at, ITEM_BOOK, b.id);
        }
        // kind 5
        for (const db::ChronicleRow& c : w_.in.chronicles) {
            if (c.site != x) {
                continue;
            }
            const int at = !p_.hold && p_.type == ST_TOWER && book_leaf_ != 0 ? book_leaf_ : h;
            book_here = book_here || at == book_leaf_;
            put(at, ITEM_CHRONICLE, c.id);
        }
        // kind 6
        if (d != nullptr && d->goal_type == GOAL_SEAL) {
            const int gate = p_.hold ? own.gate : sr.gate;
            put(gate != 0 ? gate : h, ITEM_SEAL, d->goal);
        }
        // kind 7
        if (f != nullptr && f->derived && (f->kind == SITE_KIND_TOMB || f->kind == SITE_KIND_BARROW)) {
            const int at = sr.burial != 0 ? sr.burial : h;
            if (f->kind == SITE_KIND_TOMB) {
                if (f->key != 0) {
                    put(at, ITEM_BURIAL, f->key);
                }
            } else {
                for (const auto& [figure, rest] : w_.in.resting) {
                    if (rest == x) {
                        put(at, ITEM_BURIAL, figure);
                    }
                }
            }
        }
        // kind 8
        for (std::size_t i = 0; i < links_.size(); ++i) {
            const Link& l = links_[i];
            if (l.state != LINK_LOCKED || l.a == 0) {
                continue;
            }
            const bool mine = l.b == sr.vault || l.a == sr.inhabitant || l.a == sr.burial;
            if (mine) {
                put(l.a, ITEM_KEY, static_cast<std::int64_t>(i) + 1);
            }
        }
    }
    // P6-09d 9.2 items 1 and 2: what history keeps in the hold beyond its
    // covered sites, after the items of 11
    if (p_.hold && w_.in.tuning.hold_rich == 1 && w_.in.tuning.hold_items == 1) {
        for (const HoldThing& thing : w_.hold_things(p_)) {
            int at = 0;
            if (thing.part != 0) {
                for (std::size_t i = 0; i < rooms_.size() && at == 0; ++i) {
                    if (rooms_[i].part == thing.part) {
                        at = static_cast<int>(i) + 1;
                    }
                }
                if (at == 0) {
                    continue;  // a surface plot, or one with no room
                }
            } else {
                at = seat_hall_ != 0 ? seat_hall_ : (great_hall_ != 0 ? great_hall_ : h);
            }
            put(at, thing.kind, thing.ref);
        }
    }
    if (p_.type == ST_TOWER && book_leaf_ != 0 && book_here && !room(book_leaf_).special) {
        room(book_leaf_).role = ROOM_BOOK;
    }
}

}  // namespace worldgen::derive::structures_detail
