// P6-09 7.6: family 2, the mine: a haulage way of junctions, drifts to the
// richer side and workings along them. Also lays a hold's delving levels.

#include <algorithm>
#include <cstdint>
#include <optional>

#include "structures_internal.hpp"

namespace worldgen::derive::structures_detail {

void Maker::mine_level(Level& l, const std::optional<PlanVec>& from, std::int64_t count,
                       std::span<const Spec> specs) {
    const StructuresTuning& t = w_.in.tuning;
    const StructureKit& k = k_.k;
    const int e = entry_room(l, from, true, ROOM_ENTRY);
    const Rect er = room(e).r;
    const std::int64_t rc = er.r0 + er.wr() / 2;
    // the rich side
    const std::int64_t a = 2 * er.f1 + t.ore_sample_m;
    const std::int64_t ore_r = w_.ore_at(map_of(a, t.ore_sample_m));
    const std::int64_t ore_l = w_.ore_at(map_of(a, -t.ore_sample_m));
    int rich = 1;
    if (ore_r < ore_l) {
        rich = 3;
    } else if (ore_r == ore_l) {
        rich = permille(ds(4096 * lambda(l.index) + 4094, 0), 500) ? 1 : 3;
    }
    const std::int64_t drifts = std::max<std::int64_t>(1, count);
    const std::int64_t junctions = (2 * drifts + 2) / 3;
    const std::int64_t gap_n = std::max<std::int64_t>(1, k.gap_max - k.gap_min + 1);
    const std::int64_t span_n = std::max<std::int64_t>(1, k.span_max - k.span_min + 1);
    const std::int64_t sub_n = std::max<std::int64_t>(1, k.sub_max - k.sub_min + 1);
    const auto drift = [&](int junction, int sigma) {
        const std::int64_t first = key(l, l.next_i);
        const std::int64_t workings = k.sub_min + pick_i(ds(first, 2), sub_n);
        int parent = junction;
        bool dropped = false;
        for (std::int64_t n = 0; n < workings; ++n) {
            const int idx = l.next_i++;
            if (dropped) {
                ++w_.counters.rooms_dropped;
                continue;
            }
            const auto [wf, wr] = size_of(l, idx, false);
            const std::int64_t b = key(l, idx);
            const Rect pr = room(parent).r;
            const std::int64_t slide = sigma == 1 || sigma == 3 ? plan_div(pr.wf() - wf, 2) : plan_div(pr.wr() - wr, 2);
            bool placed = false;
            for (std::int64_t at = 0; at < t.attempts && !placed; ++at) {
                const std::int64_t gamma = k_.sc(k.span_min + pick_i(dg(b, 8 * at + 3), span_n));
                const Try tr = attach(pr, wf, wr, sigma, gamma, slide);
                if (fits(l, tr.c, tr.corridor, false)) {
                    const int c = add_room(l, idx, tr.c, ROOM_WORKING, false, parent);
                    join(l, parent, c, tr, LINK_OPEN, l.rough);
                    parent = c;
                    placed = true;
                }
            }
            if (!placed) {
                dropped = true;
                ++w_.counters.rooms_dropped;
            }
        }
    };
    int prev = e;
    for (std::int64_t j = 1; j <= junctions; ++j) {
        const int idx = l.next_i++;
        const Rect pr = room(prev).r;
        const std::int64_t gamma = k_.sc(k.gap_min + pick_i(ds(key(l, idx), 0), gap_n));
        const Try tr = attach(pr, 1, 1, 0, gamma, rc - pr.r0);
        const int c = add_room(l, idx, tr.c, ROOM_JUNCTION, false, prev);
        join(l, prev, c, tr, LINK_OPEN, l.rough);
        l.junctions.push_back(c);
        drift(c, rich);
        if (j <= drifts - junctions) {
            drift(c, rich == 1 ? 3 : 1);
        }
        prev = c;
    }
    for (const Spec& s : specs) {
        place_special(l, s);
    }
    l.station = l.junctions.empty() ? e : l.junctions.back();
}

}  // namespace worldgen::derive::structures_detail
