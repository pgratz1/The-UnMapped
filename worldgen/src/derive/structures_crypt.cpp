// P6-09 7.7, 9.3: family 4, the crypt: an antechamber, a spine gallery with
// cross galleries, cells and niches off them; the plain form; the necropolis
// and the major catacomb.

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

#include "structures_internal.hpp"

namespace worldgen::derive::structures_detail {

void Maker::plain_crypt(Level& l) {
    const int seq = entry_room(l, std::nullopt, true, ROOM_BURIAL);
    Spec s;
    s.role = ROOM_BURIAL;
    s.owner = p_.owner;
    if (p_.type == ST_NECROPOLIS) {
        room(seq).site = p_.owner;
    }
    note_special(s, seq, 0);
}

void Maker::crypt_level(Level& l, const std::optional<PlanVec>& from, std::int64_t galleries,
                        std::span<const Spec> specs) {
    const StructuresTuning& t = w_.in.tuning;
    const StructureKit& k = k_.k;
    const int e = entry_room(l, from, true, ROOM_ENTRY);
    const std::int64_t span_n = std::max<std::int64_t>(1, k.span_max - k.span_min + 1);
    const std::int64_t ng = std::max<std::int64_t>(1, galleries);
    // the spine
    {
        const int idx = l.next_i++;
        const std::int64_t len = k_.sc(k.span_min + pick_i(ds(key(l, idx), 0), span_n));
        const Rect pr = room(e).r;
        const Try tr = attach(pr, len, 1, 0, 0, plan_div(pr.wr() - 1, 2));
        if (fits(l, tr.c, tr.corridor, false)) {
            const int c = add_room(l, idx, tr.c, ROOM_GALLERY, false, e);
            join(l, e, c, tr, LINK_OPEN, l.rough);
            l.spine = c;
            l.galleries.push_back(c);
        } else {
            ++w_.counters.rooms_dropped;
        }
    }
    for (std::int64_t g = 2; g <= ng; ++g) {
        const int idx = l.next_i++;
        if (l.spine == 0) {
            ++w_.counters.rooms_dropped;
            continue;
        }
        const std::int64_t len = k_.sc(k.span_min + pick_i(ds(key(l, idx), 0), span_n));
        const Rect pr = room(l.spine).r;
        const std::int64_t slide = ((g / 2) * pr.wf()) / (ng / 2 + 1);
        const Try tr = attach(pr, 1, len, g % 2 == 0 ? 1 : 3, 0, slide);
        if (fits(l, tr.c, tr.corridor, false)) {
            const int c = add_room(l, idx, tr.c, ROOM_GALLERY, false, l.spine);
            join(l, l.spine, c, tr, LINK_OPEN, l.rough);
            l.galleries.push_back(c);
        } else {
            ++w_.counters.rooms_dropped;
        }
    }
    // cells and niches
    const std::int64_t cells = k.sub_min + pick_i(ds(4096 * lambda(l.index) + 4093, 0),
                                                   std::max<std::int64_t>(1, k.sub_max - k.sub_min + 1));
    for (std::int64_t n = 0; n < cells; ++n) {
        const int idx = l.next_i++;
        const std::int64_t b = key(l, idx);
        const bool niche = permille(ds(b, 2), t.niche_permille);
        const std::pair<std::int64_t, std::int64_t> size =
            niche ? std::make_pair<std::int64_t, std::int64_t>(1, 1) : size_of(l, idx, false);
        bool placed = false;
        for (std::int64_t a = 0; a < t.attempts && !placed && !l.galleries.empty(); ++a) {
            const int g = l.galleries[static_cast<std::size_t>(
                pick_i(dg(b, 8 * a + 1), static_cast<std::int64_t>(l.galleries.size())))];
            const int sigma = (g == l.spine ? 1 : 0) + 2 * static_cast<int>(pick_i(dg(b, 8 * a + 2), 2));
            const Rect pr = room(g).r;
            const auto [lo, hi] = slide_range(pr, size.first, size.second, sigma);
            const Try tr = attach(pr, size.first, size.second, sigma, 0, lo + pick_i(dg(b, 8 * a + 4), hi - lo + 1));
            if (fits(l, tr.c, tr.corridor, true)) {
                const int c = add_room(l, idx, tr.c, niche ? ROOM_NICHE : ROOM_CHAMBER, false, g);
                join(l, g, c, tr, LINK_OPEN, l.rough);
                placed = true;
            }
        }
        if (!placed) {
            ++w_.counters.rooms_dropped;
        }
    }
    for (const Spec& s : specs) {
        place_special(l, s);
    }
}

// 9.3: the burial chambers of every main level, and the galleries each level
// has beyond its count.
std::vector<std::vector<Spec>> Maker::necropolis_specs(std::vector<std::int64_t>& extra) const {
    const StructuresTuning& t = w_.in.tuning;
    const auto levels = static_cast<std::size_t>(p_.levels);
    std::vector<std::vector<Spec>> out(levels);
    std::int64_t plain = 0;
    for (const std::int64_t x : p_.covered) {
        const db::DungeonTableRow* d = w_.dungeon(x);
        std::int64_t o = 1;
        if (d != nullptr) {
            const std::int64_t rows = std::min<std::int64_t>(p_.levels_rows, std::max<std::int64_t>(1, d->levels));
            o = p_.catacomb ? p_.levels - (p_.levels_rows - rows) : rows;
        } else if (p_.catacomb) {
            o = 1 + (plain % std::max<std::int64_t>(1, p_.levels));  // round 2, R2-2: every level
            ++plain;
        }
        o = std::min<std::int64_t>(p_.levels, std::max<std::int64_t>(1, o));
        Spec s;
        s.role = ROOM_BURIAL;
        s.site = x;
        s.owner = x;
        s.rule = 1;
        if (d != nullptr && w_.vault_needed(x)) {
            const Occupant q = w_.occupant(x);
            s.unit = true;
            s.door = q.type != 0 && q.type != 3 ? LINK_LOCKED : LINK_OPEN;
        }
        out[static_cast<std::size_t>(o) - 1U].push_back(s);
    }
    extra.assign(levels, 0);
    for (std::size_t i = 0; i < levels; ++i) {
        extra[i] = static_cast<std::int64_t>(out[i].size()) / t.necropolis_spine +
                   (p_.catacomb ? t.catacomb_galleries : 0);
    }
    return out;
}

}  // namespace worldgen::derive::structures_detail
